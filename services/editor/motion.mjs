import {add, sub, mix, mul, clamp, segmentDistance} from "./geometry.mjs";

export const radians = Math.PI / 180;
export const curve = () => ({type:0, c1:[.25,.1], c2:[.75,.9]});
export const neutral = () => ({translation:[0,0], rotation:0, scale:[1,1]});
export const atTime = (keys, time) => keys.find(k => Math.abs(k.time-time) < .0001);

export function trackKeys(clip, type, id, create = false) {
    if (!clip) return [];
    if (type === "views") return clip.views;
    const field = type === "bones" ? "bone" : "part";
    let track = clip[type].find(t => t[field] === id);
    if (!track && create) {
        track = {[field]:id, keys:[]};
        clip[type].push(track);
    }
    return track?.keys ?? [];
}

export function putKey(keys, time, values) {
    const existing = atTime(keys,time);
    if (existing) return Object.assign(existing,values);
    const key = {time, ...values};
    keys.push(key);
    keys.sort((a,b) => a.time-b.time);
    return key;
}

function eased(c, x) {
    if (c.type === 0) return x;
    if (c.type === 1) return 0;
    const bezier = (t,a,b) => 3*t*(1-t)*((1-t)*a+t*b) + t*t*t;
    let lo = 0, hi = 1;
    for (let i = 0; i < 24; i++) {
        const t = (lo+hi)/2;
        if (bezier(t,c.c1[0],c.c2[0]) < x) lo = t;
        else hi = t;
    }
    return bezier((lo+hi)/2,c.c1[1],c.c2[1]);
}

export function sample(keys, time) {
    const i = keys.findIndex(k => k.time > time + 1e-8);
    if (i === 0 || !keys.length) return null;
    if (i < 0) return keys[keys.length-1];
    const a = keys[i-1], b = keys[i];
    if (!a.curve) return a;
    const t = eased(a.curve,(time-a.time)/(b.time-a.time));
    if (a.angle) return {angle:mix(a.angle,b.angle,t).map(v => clamp(v,-1,1))};
    if (a.offsets) return {offsets:a.offsets.map((p,j) => mix(p,b.offsets[j],t))};
    return {
        rotation:a.rotation + t*(b.rotation-a.rotation),
        translation:mix(a.translation,b.translation,t),
        scale:mix(a.scale,b.scale,t)
    };
}

export function transform(m, [x,y]) {
    return [m[0]*x+m[2]*y+m[4], m[1]*x+m[3]*y+m[5]];
}
const identity = [1,0,0,1,0,0];

function compose(a, b) {
    return [
        a[0]*b[0]+a[2]*b[1], a[1]*b[0]+a[3]*b[1],
        a[0]*b[2]+a[2]*b[3], a[1]*b[2]+a[3]*b[3],
        ...transform(a,[b[4],b[5]])
    ];
}

export function inverse([a,b,c,d,x,y]) {
    const det = a*d-b*c;
    return [d/det,-b/det,-c/det,a/det,(c*y-d*x)/det,(b*x-a*y)/det];
}

function local(b, value = neutral(), sway = 0) {
    const angle = (b.rotation+value.rotation+sway)*radians;
    const s = Math.sin(angle), c = Math.cos(angle), [x,y] = value.scale;
    return [c*x,s*x,-s*y,c*y,...add(b.position,value.translation)];
}

export function evaluateBones(project, clip, time = 0, springs = new Map()) {
    const result = new Map();
    function visit(b) {
        if (result.has(b.id)) return result.get(b.id);
        const parent = b.parent && visit(project.bones.find(other => other.id === b.parent));
        const rest = compose(parent.rest || identity,local(b));
        const value = sample(trackKeys(clip,"bones",b.id),time) ?? neutral();
        const world = compose(parent.world || identity,local(b,value,springs.get(b.id)?.angle));
        const pose = {rest,world,delta:compose(world,inverse(rest))};
        result.set(b.id,pose);
        return pose;
    }
    project.bones.forEach(visit);
    return result;
}

export function bend(point, weights, bones) {
    if (!weights?.length) return point;
    let result = [0,0], sum = 0;
    for (const {bone,weight} of weights) {
        result = add(result,mul(transform(bones.get(bone).delta,point),weight));
        sum += weight;
    }
    return sum > 0 ? mul(result,1/sum) : point;
}

export function normalized(weights) {
    const live = weights.filter(w => w.weight >= 1e-5).sort((a,b) => b.weight-a.weight).slice(0,16);
    const sum = live.reduce((n,w) => n+w.weight,0);
    return live.map(w => ({bone:w.bone,weight:w.weight/sum}));
}

export function autoWeights(project, part, positions) {
    const bones = evaluateBones(project);
    const segments = project.bones.map(b => {
        const m = bones.get(b.id).rest;
        return {id:b.id, start:transform(m,[0,0]), end:transform(m,[b.length,0])};
    });
    part.boneWeights = positions.map(point => {
        const weights = segments.map(s => ({
            bone:s.id, weight:1/Math.max(2,segmentDistance(point,s.start,s.end))**2
        }));
        return normalized(weights.sort((a,b) => b.weight-a.weight).slice(0,4));
    });
}

function phase(id) {
    let hash = 2166136261;
    for (const byte of new TextEncoder().encode(id)) hash = Math.imul(hash ^ byte,16777619);
    return (hash >>> 0) % 6283 / 1000;
}

export const demoDuration = 7.5;
export const turnAngle = seconds => [Math.sin(seconds*.78),Math.sin(seconds*1.11)*.9];
export function demoAngle(seconds) {
    if (seconds <= 0 || seconds >= 4) return [0,0];
    return turnAngle(seconds);
}

export class Springs {
    states = new Map();
    last = null;

    reset() {
        this.states.clear();
        this.jump();
    }

    jump() {
        // A discontinuous pose change has no velocity. Keep the current spring displacement.
        this.last = null;
    }

    step(project, angle, dt, time, jumped = false) {
        const delta = sub(angle,jumped ? angle : this.last ?? angle);
        this.last = angle;
        if (dt <= 0) return;
        const span = clamp(dt,1/240,.05);
        const velocity = mul(delta,1/span);
        const activity = Math.min(1,Math.hypot(...velocity)/1.5);
        const steps = Math.ceil(span/.008), h = span/steps;
        const rig = evaluateBones(project);
        const active = new Map();
        for (const [id,{rest}] of rig) {
            const bone = project.bones.find(b => b.id === id);
            if (!bone.physics || bone.physics.anchored) continue;
            const drive = velocity[0]*rest[1]-velocity[1]*rest[0];
            const seed = phase(id);
            const breath = Math.sin(time*.9+seed*.5)*2.4 + Math.sin(time*2.3+seed)*activity*1.6;
            const state = this.states.get(id) ?? {angle:0,velocity:0};
            active.set(id,{state, bone, target:drive*bone.physics.drive*16+breath});
        }
        this.states = new Map(Array.from(active,([id,v]) => [id,v.state]));
        for (let i = 0; i < steps; i++) {
            for (const {state, bone, target} of active.values()) {
                const {stiffness,damping,maxAngle} = bone.physics;
                const parentSpeed = this.states.get(bone.parent)?.velocity ?? 0;
                state.velocity += ((target-parentSpeed*.05-state.angle)*stiffness-state.velocity*damping)*h;
                state.angle += state.velocity*h;
                const over = Math.abs(state.angle)-maxAngle;
                if (maxAngle > 0 && over > 0) {
                    const margin = maxAngle*.15;
                    state.angle = Math.sign(state.angle)*(maxAngle+margin*(1-Math.exp(-over/margin)));
                    state.velocity *= .6;
                }
            }
        }
    }
}
