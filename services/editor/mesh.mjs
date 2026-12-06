import {
    add, sub, mul, clamp, distance, bounds, grid, gridIndex, locate, weighted, triangulate,
    edges, edgeId, constrain, insideLoop, smooth, zero, turn
} from "./geometry.mjs";
import {GROUP, PLANE, locked} from "./project.mjs";
import {angleKey, frame, pose, residual} from "./pose.mjs";
import {normalized, sample, trackKeys, putKey, curve, atTime} from "./motion.mjs";

const emptyNode = rest => ({rest, setup:zero(), corner:false, pose:grid.map(zero)});

export function newPart(name, role, center, size = [48,36]) {
    const [x,y] = center, [w,h] = mul(size,.5);
    const corners = [[x-w,y-h],[x+w,y-h],[x+w,y+h],[x-w,y+h]];
    const line = role === 4;
    const nodes = [...corners,center].map(emptyNode);
    for (const n of nodes.slice(0,4)) n.corner = true;
    return {
        id:crypto.randomUUID(), name, role, binding:PLANE, parent:"", visible:true, locked:false,
        collapsed:false, clip:false, mirror:false, captured:false, winding:false,
        style:{fill:0xffba54,stroke:0x1d1921,width:2,alpha:1,hasFill:!line && role !== GROUP,hasStroke:line},
        paths:[{closed:!line, points:line ? [[x-w,y],[x,y-h],[x+w,y]] : corners}],
        nodes, triangles:triangulate(nodes.map(n => n.rest)), constraints:[], contours:[],
        viewBasis:grid.map((_,i) => i), angleKeys:[], boneWeights:[], paintSamples:[], clipSamples:grid.map(() => -1)
    };
}

export function groupParts(project, selected, name) {
    const groups = selected.filter(p => p.role === GROUP);
    const members = selected.filter(p => p.role !== GROUP);
    if (groups.length > 1 || !members.length) throw Error("group");
    const id = groups[0]?.id;
    if (id) members.push(...project.parts.filter(p => p.parent === id && !members.includes(p)));
    const points = [];
    for (const angle of grid) {
        const view = frame(project,angle);
        for (const p of members) points.push(...pose(p,view).nodes);
    }
    const box = bounds(points);
    const group = newPart(groups[0]?.name ?? name,GROUP,
        [box.left+box.width/2,box.top+box.height/2],[box.width*1.1+1,box.height*1.1+1]);
    if (id) {
        group.id = id;
        group.visible = groups[0].visible;
        project.parts[project.parts.indexOf(groups[0])] = group;
    } else project.parts.push(group);
    for (const p of members) p.parent = group.id;
    return group;
}

function protectedEdges(part) {
    return [...part.constraints,...part.contours.flatMap(edges)];
}

function retessellate(part) {
    const points = part.nodes.map(n => n.rest);
    let faces = triangulate(points);
    const protectedIds = new Set();
    for (const [a,b] of protectedEdges(part)) {
        if (!constrain(points,faces,a,b,protectedIds)) throw Error("edge");
        protectedIds.add(edgeId(a,b));
    }
    if (part.contours.length) {
        const loops = part.contours.map(loop => loop.map(i => points[i]));
        faces = faces.filter(([a,b,c]) => {
            const mid = mul(add(add(points[a],points[b]),points[c]),1/3);
            return loops.some(loop => insideLoop(loop,mid));
        });
    }
    part.triangles = faces;
}

export function connect(part, a, b) {
    const faces = part.triangles.map(f => [...f]);
    const fixed = new Set(protectedEdges(part).map(e => edgeId(...e)));
    if (fixed.has(edgeId(a,b))) return;
    if (!constrain(part.nodes.map(n => n.rest),faces,a,b,fixed)) throw Error("edge");
    part.triangles = faces;
    part.constraints.push([a,b]);
}

function remap(project, part, rest, indices) {
    const points = part.nodes.map(n => n.rest);
    const weights = rest.map((p,i) => indices?.[i] !== undefined
        ? {ids:[indices[i]],weights:[1]} : locate(points,part.triangles,p));
    const interpolate = values => weights.map(w => weighted(values,w));
    const setup = interpolate(part.nodes.map(n => n.setup));
    const poses = grid.map((_,k) => interpolate(part.nodes.map(n => n.pose[k])));
    part.nodes = rest.map((p,i) => ({
        rest:p, setup:setup[i], pose:poses.map(row => row[i]), corner:part.nodes[indices?.[i]]?.corner ?? false
    }));
    for (const k of part.angleKeys) if (k.offsets.length) k.offsets = interpolate(k.offsets);
    for (const clip of project.animations) {
        for (const k of trackKeys(clip,"deforms",part.id)) k.offsets = interpolate(k.offsets);
    }
    if (part.boneWeights.length) {
        part.boneWeights = weights.map(w => {
            const totals = new Map();
            w.ids.forEach((id,j) => {
                for (const {bone,weight} of part.boneWeights[id])
                    totals.set(bone,(totals.get(bone) ?? 0)+weight*w.weights[j]);
            });
            return normalized(Array.from(totals,([bone,weight]) => ({bone,weight})));
        });
    }
}

export function insertNode(project, part, positions, at) {
    const hit = locate(positions,part.triangles,at);
    const rest = part.nodes.map(n => n.rest), p = weighted(rest,hit);
    if (!hit.inside || rest.some(q => distance(q,p)<.001) || rest.length >= 256) throw Error("node");
    remap(project,part,[...rest,p],rest.map((_,i) => i));
    retessellate(part);
    return rest.length;
}

export function removeNodes(project, part, selected) {
    const keep = part.nodes.flatMap((n,i) => n.corner || !selected.has(i) ? [i] : []);
    if (keep.length < 4 || keep.length === part.nodes.length) throw Error("node");
    remap(project,part,keep.map(i => part.nodes[i].rest),keep);
    part.constraints = part.constraints.filter(pair => pair.every(i => keep.includes(i))).map(pair => pair.map(i => keep.indexOf(i)));
    part.contours = part.contours.map(loop => loop.map(i => keep.indexOf(i)));
    retessellate(part);
}

export function rebuild(project, part) {
    const points = part.paths.flatMap(path => path.points);
    const box = bounds(points);
    const rest = [];
    const stride = Math.max(1,Math.ceil(points.length/140));
    for (let i = 0; i < points.length; i += stride) {
        if (rest.every(q => distance(points[i],q) > .01)) rest.push(points[i]);
    }
    const corners = [[box.left-1,box.top-1],[box.right+1,box.top-1],[box.right+1,box.bottom+1],[box.left-1,box.bottom+1]];
    remap(project,part,[...corners,...rest]);
    for (const n of part.nodes.slice(0,4)) n.corner = true;
    part.constraints = [];
    part.contours = [];
    retessellate(part);
}

export function influence(part, positions, selected, radius) {
    if (!selected.size) return positions.map(() => 1);
    if (radius <= 0) return positions.map((_,i) => Number(selected.has(i)));
    // A mesh has at most 256 vertices. Multi-source Dijkstra keeps disconnected pieces isolated.
    const adjacent = positions.map(() => new Set());
    for (const face of part.triangles) {
        for (const [a,b] of edges(face)) {
            adjacent[a].add(b);
            adjacent[b].add(a);
        }
    }
    const distances = positions.map((_,i) => selected.has(i) ? 0 : Infinity);
    const visited = new Set();
    while (true) {
        let current = -1, best = radius;
        for (let i = 0; i < distances.length; i++) {
            if (!visited.has(i) && distances[i] < best) {
                current = i;
                best = distances[i];
            }
        }
        if (current < 0) break;
        visited.add(current);
        for (const next of adjacent[current]) {
            const length = Math.max(.0001,distance(positions[current],positions[next]));
            distances[next] = Math.min(distances[next],best+length);
        }
    }
    return distances.map(d => 1-smooth(clamp(d/radius,0,1)));
}

export function deformation(part, points, weights, start, current, tool) {
    const movable = points.filter((_,i) => weights[i] === 1);
    const center = mul(movable.reduce(add,zero()),1/movable.length);
    const a = sub(start,center), b = sub(current,center);
    const nearCenter = Math.hypot(...a) < 2;
    const horizontal = (current[0]-start[0])*.025;
    const rotation = nearCenter ? horizontal : Math.atan2(b[1],b[0])-Math.atan2(a[1],a[0]);
    const scale = clamp(nearCenter ? Math.exp(horizontal) : Math.hypot(...b)/Math.hypot(...a),.1,5);
    const deltas = points.map((p,i) => {
        let delta = sub(current,start);
        const [x,y] = sub(p,center);
        if (tool === "rotate") {
            const c = Math.cos(rotation), s = Math.sin(rotation);
            delta = [x*c-y*s-x,x*s+y*c-y];
        }
        if (tool === "scale") delta = mul([x,y],scale-1);
        return mul(delta,weights[i]);
    });
    if (part.mirror) {
        const rest = part.nodes.map(n => n.rest), box = bounds(rest);
        const primary = deltas.slice();
        rest.forEach(([x,y],i) => {
            if (!weights[i]) return;
            const target = [box.left+box.right-x,y];
            let j = -1, best = .25;
            rest.forEach((q,k) => {
                const d = distance(q,target);
                if (d < best) { j = k; best = d; }
            });
            if (j >= 0 && weights[j] < weights[i]) deltas[j] = [-primary[i][0],primary[i][1]];
        });
    }
    return deltas;
}

// A drag is evaluated from its starting pose. Share paths, rest coordinates and triangles
// so rendering can reuse the original barycentric bindings on every frame.
export function dragProject(project, id, mode, clipId) {
    const affected = p => p.id === id || p.parent === id;
    if (mode === "animation") {
        const ids = new Set(project.parts.filter(affected).map(p => p.id));
        const animations = project.animations.map(clip => {
            if (clip.id !== clipId) return clip;
            const deforms = clip.deforms.map(track => ids.has(track.part)
                ? {...track, keys:track.keys.map(key => ({...key}))} : track);
            return {...clip,deforms};
        });
        return {...project,animations};
    }
    const parts = project.parts.map(p => {
        if (!affected(p)) return p;
        const nodes = p.nodes.map(n => ({...n,pose:n.pose.slice()}));
        return {...p,nodes,angleKeys:p.angleKeys.map(k => ({...k}))};
    });
    return {...project,parts};
}

function setOffsets(part, view, mode, deltas) {
    if (mode === "animation") {
        const keys = trackKeys(view.clip,"deforms",part.id,true);
        const current = sample(keys,view.time)?.offsets ?? part.nodes.map(zero);
        putKey(keys,view.time,{offsets:current.map((p,i) => add(p,deltas[i])),curve:atTime(keys,view.time)?.curve ?? curve()});
    } else if (mode === "base") {
        const {project} = pose(part,view);
        part.nodes.forEach((n,i) => {
            let delta = deltas[i];
            if (part.binding !== PLANE) {
                const q = add(n.rest,n.setup), p = project(q);
                const x = sub(project(add(q,[.01,0])),p), y = sub(project(add(q,[0,.01])),p);
                const det = turn([0,0],x,y);
                if (Math.abs(det) > 1e-10) delta = mul([turn([0,0],delta,y),turn([0,0],x,delta)],.01/det);
            }
            n.setup = add(n.setup,delta);
        });
    } else {
        const index = gridIndex(view.angle);
        if (index >= 0) part.nodes.forEach((n,i) => { n.pose[index] = add(n.pose[index],deltas[i]); });
        else {
            const key = angleKey(part,view.angle);
            key.offsets = key.offsets.map((p,i) => add(p,deltas[i]));
        }
    }
}

export function moveNodes(project, part, view, mode, deltas) {
    if (part.role === GROUP) {
        const members = project.parts.filter(p => p.parent === part.id && !locked(project,p));
        const views = mode === "base" ? grid.map(angle => frame(project,angle)) : [view];
        for (const sample of views) {
            const cage = pose(part,sample).nodes;
            for (const p of members) {
                const change = pose(p,sample).nodes.map(q => weighted(deltas,locate(cage,part.triangles,q)));
                setOffsets(p,sample,mode === "base" ? "view" : mode,change);
            }
        }
    }
    setOffsets(part,view,mode,deltas);
}

export function resetPose(part, angle) {
    const i = gridIndex(angle);
    if (i >= 0) {
        part.viewBasis[i] = i;
        for (const n of part.nodes) n.pose[i] = zero();
    }
    const k = part.angleKeys.find(k => distance(k.angle,angle)<.0001);
    if (k) {
        k.offsets = [];
        k.hasProjection = false;
        if (!k.hasOrder && !k.hasVisible) part.angleKeys.splice(part.angleKeys.indexOf(k),1);
    }
}

export function copyPose(project, part, from, to) {
    const wanted = pose(part,frame(project,from)).nodes;
    const key = angleKey(part,to);
    key.hasProjection = true;
    key.projection = [...from];
    key.offsets = part.nodes.map(zero);
    const current = pose(part,frame(project,to)).nodes;
    key.offsets = wanted.map((p,i) => sub(p,current[i]));
}

export function mirrorColumn(part, source) {
    const points = part.nodes.map(n => n.rest), box = bounds(points);
    const mirrored = points.map(([x,y]) => locate(points,part.triangles,[box.left+box.right-x,y]));
    for (let i = source; i < 9; i += 3) {
        const dest = i+2-2*source, basis = part.viewBasis[i];
        part.viewBasis[dest] = basis+2-2*(basis%3);
        const extra = residual(part,grid[i]);
        const values = part.nodes.map((n,j) => add(n.pose[i],extra[j]));
        const key = part.angleKeys.find(k => gridIndex(k.angle) === dest);
        if (key) { key.offsets = []; key.hasProjection = false; }
        part.nodes.forEach((n,j) => {
            const [x,y] = weighted(values,mirrored[j]);
            n.pose[dest] = [-x,y];
        });
    }
}
