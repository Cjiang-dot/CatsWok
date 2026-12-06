import {add, sub, mul, mix, clamp, smooth, distance, cell, grid, gridIndex, same, locate, weighted, triangulate, zero} from "./geometry.mjs";
import {bend, evaluateBones, sample, trackKeys} from "./motion.mjs";
import {PLANE} from "./project.mjs";

// Legacy hood projects store points on the shell, face, brim, stem or leaf.
// Captured v5 artwork stores the nine projected poses directly in canvas coordinates.
function surface(binding, [yaw,pitch]) {
    const cy = Math.cos(yaw*.576), sy = Math.sin(yaw*.576);
    const cp = Math.cos(pitch*.285), sp = Math.sin(pitch*.285);
    const origin = [191+yaw*4.5,121+pitch*3.6];
    const project = (x,y,z) => add(origin,[x*cy+z*sy,y*cp+(z*cy-x*sy)*sp]);
    const a = 102.4, b = 73, c = 84;
    const xx = (a*cy)**2+(c*sy)**2, xy = (c*c-a*a)*cy*sy*sp;
    const yy = (a*sy*sp)**2+(b*cp)**2+(c*cy*sp)**2;
    const det = Math.sqrt(Math.max(.001,xx*yy-xy*xy)), scale = Math.sqrt(xx+yy+2*det);
    function shell(x,y) {
        const body = add(origin,[((xx+det)*x/a+xy*y/b)/scale,(xy*x/a+(yy+det)*y/b)/scale]);
        return mix(body,project(x,y,-12),smooth(clamp((-39-y)/55,0,1)));
    }
    return ([sx,sy]) => {
        const x = (sx-360)*.4, y = (sy-458)*.4;
        if (binding === 0) return shell(x,y);
        if (binding === 1) return project(x,y,58*Math.sqrt(Math.max(0,1-(x/82)**2-(y/62)**2)));
        if (binding === 2) return mix(project(x,y,26),shell(x,y),smooth(clamp((-3-y)/50,0,1)));
        const along = clamp(((x-3)*52-(y+77)*38)/(52**2+38**2),0,1);
        const curl = binding === 4 ? 7*Math.sin(along*Math.PI) : 0;
        return add(project(x,y,-12+curl),sub(shell(0,-72.4),project(0,-72.4,-12)));
    };
}

const angleMeshes = new WeakMap();

function angleWeights(part, angle) {
    const direct = part.angleKeys.find(k => same(k.angle,angle));
    if (direct) return [[direct,1]];
    if (!part.angleKeys.some(k => k.offsets.length || k.hasProjection)) return [];
    const points = [...grid], keys = grid.map(() => null);
    for (const key of part.angleKeys) {
        let i = gridIndex(key.angle);
        if (i < 0) i = points.push(key.angle)-1;
        keys[i] = key;
    }
    // Only the key coordinates define this triangulation. Offsets change throughout a drag.
    let cached = angleMeshes.get(part.triangles);
    if (!cached || cached.points.length !== points.length ||
        points.some(([x,y],i) => x !== cached.points[i][0] || y !== cached.points[i][1])) {
        cached = {points:points.map(p => [...p]),triangles:triangulate(points)};
        angleMeshes.set(part.triangles,cached);
    }
    const {ids,weights} = locate(points,cached.triangles,angle);
    return ids.flatMap((id,i) => keys[id] && weights[i] > 1e-6 ? [[keys[id],weights[i]]] : []);
}

function baseProjection(part, angle) {
    const current = surface(part.binding,angle);
    const changes = cell(angle).weights.flatMap(([index,weight]) => {
        const target = part.viewBasis[index];
        if (index === target || !weight) return [];
        return [{from:surface(part.binding,grid[index]), to:surface(part.binding,grid[target]), weight}];
    });
    return p => changes.reduce((q,c) => add(q,mul(sub(c.to(p),c.from(p)),c.weight)),current(p));
}

function projection(part, angle, keys) {
    if (part.binding === PLANE) return p => p;
    const base = baseProjection(part,angle);
    const changes = keys.filter(([k]) => k.hasProjection).map(([k,weight]) => ({
        from:baseProjection(part,k.angle), to:baseProjection(part,k.projection), weight
    }));
    return p => changes.reduce((q,c) => add(q,mul(sub(c.to(p),c.from(p)),c.weight)),base(p));
}

export function residual(part, angle) {
    const keys = angleWeights(part,angle);
    return part.nodes.map((_,i) => keys.reduce((p,[k,w]) => add(p,mul(k.offsets[i] ?? zero(),w)),zero()));
}

export function angleKey(part, angle) {
    let key = part.angleKeys.find(k => same(k.angle,angle));
    if (!key) {
        key = {angle:[...angle], offsets:residual(part,angle), hasVisible:false, visible:true,
            hasOrder:false, order:0, hasProjection:false, projection:[0,0]};
        part.angleKeys.push(key);
    }
    if (!key.offsets.length) key.offsets = part.nodes.map(zero);
    return key;
}

export function layerState(part, index, angle, clip, time) {
    const animated = sample(trackKeys(clip,"layers",part.id),time);
    if (animated) return {visible:animated.visible, order:animated.order};
    const fixed = part.role <= 2 ? part.role*10 : 100+index*10;
    const closest = grid.reduce((a,b) => distance(angle,b) < distance(angle,a)-1e-7 ? b : a);
    function override(flag, field, fallback) {
        let d = distance(angle,closest), value = fallback;
        for (const key of part.angleKeys) {
            if (!key[flag]) continue;
            const delta = distance(angle,key.angle);
            if ((same(key.angle,closest) && delta <= d) || delta < d-1e-7) {
                value = key[field];
                d = delta;
            }
        }
        return value;
    }
    return {visible:override("hasVisible","visible",part.visible), order:override("hasOrder","order",fixed)};
}

export function frame(project, angle, clip = null, time = 0, springs) {
    const bones = evaluateBones(project,clip,time,springs);
    const states = new Map(project.parts.map((p,i) => [p.id,layerState(p,i,angle,clip,time)]));
    for (const part of project.parts) {
        if (part.parent && !states.get(part.parent).visible) states.get(part.id).visible = false;
    }
    return {angle,clip,time,bones,states,cell:cell(angle)};
}

export function pose(part, view) {
    const keys = angleWeights(part,view.angle);
    const project = projection(part,view.angle,keys);
    const offsets = sample(trackKeys(view.clip,"deforms",part.id),view.time)?.offsets;
    const nodes = part.nodes.map((n,i) => {
        let p = project(bend(add(n.rest,n.setup),part.boneWeights[i],view.bones));
        for (const [k,w] of view.cell.weights) if (w) p = add(p,mul(n.pose[k],w));
        for (const [key,w] of keys) if (key.offsets[i]) p = add(p,mul(key.offsets[i],w));
        return offsets ? add(p,offsets[i]) : p;
    });
    return {nodes,project};
}

// Reuse rest-space bindings during drags and playback. Topology edits replace triangles.
const bindings = new WeakMap();
export function paths(part, posed) {
    let weights = bindings.get(part.triangles);
    if (!weights) {
        const rest = part.nodes.map(n => n.rest);
        weights = part.paths.map(path => path.points.map(p => locate(rest,part.triangles,p)));
        bindings.set(part.triangles,weights);
    }
    const offsets = posed.nodes.map((p,i) => sub(p,posed.project(part.nodes[i].rest)));
    return part.paths.map((path,i) => ({
        closed:path.closed,
        points:path.points.map((p,j) => add(posed.project(p),weighted(offsets,weights[i][j])))
    }));
}
