import {edges, edgeId, grid, same, turn} from "./geometry.mjs";

export const GROUP = 5, MASK = 6, PLANE = 5;
export const maxBytes = 16 * 1024 * 1024;
export const partById = (project, id) => project.parts.find(p => p.id === id);
export const locked = (project, part) => part.locked || !!partById(project, part.parent)?.locked;
export const defaultPhysics = () => ({anchored:true, stiffness:120, damping:12, maxAngle:28, drive:1});
export const clone = value => globalThis.structuredClone ? structuredClone(value) : JSON.parse(JSON.stringify(value));
export function newId() {
    if (globalThis.crypto?.randomUUID) return crypto.randomUUID();
    const bytes = crypto.getRandomValues(new Uint8Array(16));
    bytes[6] = (bytes[6] & 15) | 64;
    bytes[8] = (bytes[8] & 63) | 128;
    const hex = Array.from(bytes,b => b.toString(16).padStart(2,"0")).join("");
    return [hex.slice(0,8),hex.slice(8,12),hex.slice(12,16),hex.slice(16,20),hex.slice(20)].join("-");
}
export const blankClip = name => ({
    id:newId(), name, duration:2, fps:30, loop:true, bones:[], views:[], layers:[], deforms:[]
});

function check(condition, field) {
    if (!condition) throw Error(field);
}

function list(array, field, min = 0, max = 100000) {
    check(Array.isArray(array) && array.length >= min && array.length <= max, field);
    return array;
}

function number(v, lo, hi, field, integer = false) {
    check(Number.isFinite(v) && v >= lo && v <= hi && (!integer || Number.isInteger(v)), field);
}

function point(p, limit = 100000) {
    for (const v of list(p, "xy", 2, 2)) number(v, -limit, limit, "xy");
}
function points(values, count) {
    for (const p of list(values, "offsets", count, count)) point(p);
}

function ids(items) {
    const result = new Map();
    for (const item of items) {
        check(typeof item.id === "string" && item.id && !result.has(item.id), "id");
        check(typeof item.name === "string", "name");
        result.set(item.id, item);
    }
    return result;
}

function upgrade(p) {
    const version = p.version;
    number(version, 1, 5, "version", true);
    for (const part of p.parts) {
        if (version < 2) part.contours = [];
        if (version < 3) Object.assign(part, {parent:"", collapsed:false, viewBasis:grid.map((_,i) => i)});
        if (version < 4) Object.assign(part, {angleKeys:[], boneWeights:[]});
        if (version < 5) Object.assign(part, {captured:false, winding:false, paintSamples:[], clipSamples:grid.map(() => -1)});
    }
    if (version < 4) Object.assign(p, {monitors:clone(grid), bones:[], animations:[]});
    if (version < 5) p.asset = {vector:false, category:"", center:[191,111], size:[285,270], clips:[]};
    p.version = 5;
}

function validatePart(p, parts, bones, clipCount) {
    number(p.binding, 0, PLANE, "binding", true);
    number(p.role, 0, MASK, "role", true);
    check(!p.parent || (parts.get(p.parent)?.role === GROUP && p.role !== GROUP), "parent");
    check(p.role !== GROUP || p.binding === PLANE, "group");
    for (const flag of [p.visible,p.locked,p.clip,p.mirror,p.collapsed,p.captured,p.winding,p.style.hasFill,p.style.hasStroke])
        check(typeof flag === "boolean", "flags");
    for (const color of [p.style.fill,p.style.stroke]) number(color,0,0xffffff,"color",true);
    number(p.style.alpha,0,1,"alpha");
    number(p.style.width,0,40,"width");
    for (const path of list(p.paths,"paths",1,32)) {
        check(typeof path.closed === "boolean","closed");
        for (const v of list(path.points,"points",path.closed ? 3 : 2,12000)) point(v);
    }
    for (const node of list(p.nodes,"nodes",4,256)) {
        point(node.rest);
        point(node.setup);
        points(node.pose,9);
        check(typeof node.corner === "boolean","corner");
    }
    const count = p.nodes.length;
    const index = i => number(i,0,count-1,"node index",true);
    const sides = new Set();
    for (const face of list(p.triangles,"triangles",1,1024)) {
        list(face,"triangle",3,3).forEach(index);
        check(Math.abs(turn(...face.map(i => p.nodes[i].rest))) >= 1e-5,"triangle");
        for (const edge of edges(face)) sides.add(edgeId(...edge));
    }
    for (const edge of list(p.constraints,"constraints",0,1024)) {
        list(edge,"edge",2,2).forEach(index);
        check(sides.has(edgeId(...edge)),"edge");
    }
    for (const loop of list(p.contours,"contours",0,32)) {
        list(loop,"contour",3,256).forEach(index);
        check(new Set(loop).size === loop.length && loop.every(i => p.nodes[i].corner),"contour");
        for (const edge of edges(loop)) check(sides.has(edgeId(...edge)),"contour edge");
    }
    for (const i of list(p.viewBasis,"viewBasis",9,9)) number(i,0,8,"viewBasis",true);
    for (const k of list(p.angleKeys,"angleKeys",0,128)) {
        point(k.angle,1);
        point(k.projection,1);
        number(k.order,-10000,10000,"order",true);
        check(p.angleKeys.find(other => same(other.angle,k.angle)) === k,"angleKeys");
        if (list(k.offsets,"offsets").length) points(k.offsets,count);
    }
    if (list(p.boneWeights,"boneWeights").length) {
        check(p.boneWeights.length === count,"boneWeights");
        for (const row of p.boneWeights) {
            const seen = new Set();
            let total = 0;
            for (const influence of list(row,"weights",0,16)) {
                check(bones.has(influence.bone) && !seen.has(influence.bone),"bone");
                seen.add(influence.bone);
                number(influence.weight,0,1,"weight");
                total += influence.weight;
            }
            check(!row.length || Math.abs(1-total) < 0.0002,"weights");
        }
    }
    for (const i of list(p.clipSamples,"clipSamples",9,9)) number(i,-1,clipCount-1,"clip",true);
    const samples = p.captured ? 9 : 0;
    for (const paint of list(p.paintSamples,"paintSamples",samples,samples)) {
        number(paint.kind,0,2,"paint",true);
        point(paint.start);
        point(paint.end);
        point(paint.focus);
        number(paint.width,0,100,"width");
        let previous = 0;
        for (const [position,color] of list(paint.stops,"stops",1,16)) {
            number(position,previous,1,"stop");
            number(color,0,0xffffffff,"argb",true);
            previous = position;
        }
    }
}

function validateClips(clips, parts) {
    const done = new Set();
    function visit(i, depth) {
        number(i,0,clips.length-1,"clip",true);
        if (done.has(i)) return;
        check(depth <= 64,"clip cycle");
        const c = clips[i];
        number(c.op,0,7,"op",true);
        if (c.op === 2) check(parts.get(c.mask)?.role === MASK,"mask");
        if (c.op >= 3) {
            visit(c.left,depth+1);
            visit(c.right,depth+1);
        }
        done.add(i);
    }
    clips.forEach((_,i) => visit(i,0));
}

function validateAnimation(clip, parts, bones) {
    number(clip.duration,0.1,120,"duration");
    number(clip.fps,1,120,"fps",true);
    check(typeof clip.loop === "boolean","loop");
    function keys(values, type, target) {
        let previous = -1;
        for (const k of list(values,"keys",0,2048)) {
            number(k.time,0,clip.duration,"time");
            check(k.time > previous,"time order");
            previous = k.time;
            if (type === "views") point(k.angle,1);
            if (type === "deforms") points(k.offsets,target.nodes.length);
            if (type === "bones") {
                point(k.translation);
                number(k.rotation,-36000,36000,"rotation");
                point(k.scale,20);
                check(k.scale.every(v => v >= .05),"scale");
            }
            if (type === "layers") {
                number(k.order,-10000,10000,"order",true);
                check(typeof k.visible === "boolean","visible");
            } else {
                number(k.curve.type,0,2,"curve",true);
                const {c1,c2} = k.curve;
                point(c1);
                point(c2);
                number(c1[0],0,c2[0],"curve");
                number(c2[0],0,1,"curve");
                for (const c of [c1,c2]) number(c[1],-2,3,"curve");
            }
        }
    }
    keys(clip.views,"views");
    for (const type of ["bones","layers","deforms"]) {
        const seen = new Set();
        for (const track of list(clip[type],type)) {
            const id = type === "bones" ? track.bone : track.part;
            const target = (type === "bones" ? bones : parts).get(id);
            check(target && !seen.has(id),type);
            seen.add(id);
            keys(track.keys,type,target);
        }
    }
}

export function validate(p) {
    check(p.format === "CatKitchenMesh" && p.version === 5,"CatKitchenMesh");
    check(typeof p.name === "string" && typeof p.asset.vector === "boolean","asset");
    number(p.skin,0,4,"skin",true);
    point(p.asset.center);
    point(p.asset.size,10000);
    check(p.asset.size.every(v => v >= 1),"size");
    for (const view of list(p.monitors,"monitors",9,9)) point(view,1);
    const parts = ids(list(p.parts,"parts",1,512));
    const bones = ids(list(p.bones,"bones",0,64));
    for (const b of p.bones) {
        point(b.position);
        number(b.rotation,-36000,36000,"rotation");
        number(b.length,1,2000,"length");
        if (b.physics) {
            check(typeof b.physics.anchored === "boolean","anchored");
            number(b.physics.stiffness,0,5000,"stiffness");
            number(b.physics.damping,0,500,"damping");
            number(b.physics.maxAngle,0,180,"maxAngle");
            number(b.physics.drive,-10,10,"drive");
        }
        let parent = b.parent;
        const seen = new Set([b.id]);
        while (parent) {
            check(bones.has(parent) && !seen.has(parent),"bone parent");
            seen.add(parent);
            parent = bones.get(parent).parent;
        }
    }
    validateClips(list(p.asset.clips,"clips",0,16384),parts);
    let total = 0;
    for (const part of p.parts) {
        try { validatePart(part,parts,bones,p.asset.clips.length); }
        catch (e) { throw Error(part.name + " / " + e.message); }
        for (const path of part.paths) total += path.points.length;
    }
    check(total <= 100000,"points");
    ids(list(p.animations,"animations",0,32));
    for (const clip of p.animations) validateAnimation(clip,parts,bones);
    return p;
}

export function parseProject(text) {
    check(new TextEncoder().encode(text).length <= maxBytes,"16 MiB");
    const p = JSON.parse(text.replace(/^\uFEFF/,""));
    check(p?.format === "CatKitchenMesh","CatKitchenMesh");
    upgrade(p);
    return validate(p);
}

export function serialize(p) {
    const text = JSON.stringify(validate(p)) + "\n";
    check(new TextEncoder().encode(text).length <= maxBytes,"16 MiB");
    return text;
}
