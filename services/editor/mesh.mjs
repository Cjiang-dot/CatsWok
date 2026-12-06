import {
    add, sub, mul, clamp, distance, bounds, grid, gridIndex, locate, weighted, triangulate,
    edges, edgeId, constrain, insideLoop, smooth, zero, turn, segmentDistance, same, cross
} from "./geometry.mjs";
import {GROUP, PLANE, locked, newId} from "./project.mjs";
import {EditorError} from "./errors.mjs";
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
        id:newId(), name, role, binding:PLANE, parent:"", visible:true, locked:false,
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
    if (groups.length > 1 || !members.length) throw new EditorError("badGroup");
    const group = groups[0] ?? newPart(name,GROUP,project.asset.center);
    if (!groups.length) project.parts.push(group);
    for (const p of members) p.parent = group.id;
    fitGroup(project,group.id);
    return group;
}

export function fitGroup(project, id) {
    if (!id) return;
    const group = project.parts.find(p => p.id === id);
    const members = project.parts.filter(p => p.parent === id);
    if (!members.length) return;
    const points = [];
    for (const angle of grid) {
        const view = frame(project,angle);
        for (const p of members) points.push(...pose(p,view).nodes);
    }
    const box = bounds(points);
    const cage = newPart(group.name,GROUP,
        [box.left+box.width/2,box.top+box.height/2],[box.width*1.1+1,box.height*1.1+1]);
    // Child layers already carry previous group drags. Refit the cage while preserving
    // per-view visibility, ordering, and the node count expected by animation tracks.
    remap(project,group,cage.nodes.map(n => n.rest));
    for (const k of group.angleKeys) k.offsets = [];
    Object.assign(group,{paths:cage.paths,nodes:cage.nodes,triangles:cage.triangles,contours:[],constraints:[],boneWeights:[]});
}

export function swapBaseLayers(project, first, second) {
    const parts = project.parts;
    const i = parts.indexOf(first), j = parts.indexOf(second);
    [parts[i],parts[j]] = [second,first];
    // Captured projects already key the paint order. Swap those slots too, leaving
    // visibility and deformation attached to the original layers.
    for (const key of first.angleKeys) {
        if (!key.hasOrder) continue;
        const other = second.angleKeys.find(k => k.hasOrder && same(k.angle,key.angle));
        if (other) [key.order,other.order] = [other.order,key.order];
    }
}

function protectedEdges(part) {
    return [...part.constraints,...part.contours.flatMap(edges)];
}

function retessellate(part) {
    const points = part.nodes.map(n => n.rest);
    let faces = triangulate(points);
    const protectedIds = new Set();
    for (const [a,b] of protectedEdges(part)) {
        if (!constrain(points,faces,a,b,protectedIds)) throw new EditorError("connectEdge");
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
    if (!constrain(part.nodes.map(n => n.rest),faces,a,b,fixed)) throw new EditorError("connectEdge");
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
    const rest = part.nodes.map(n => n.rest), index = rest.length;
    let p = weighted(rest,hit);
    if (!hit.inside) throw new EditorError("outsideMesh");
    if (index >= 256) throw new EditorError("nodeLimit");
    const side = edges(hit.ids).find(([a,b]) => segmentDistance(p,rest[a],rest[b])<.02);
    if (side) {
        const [a,b] = side, axis = sub(rest[b],rest[a]), offset = sub(p,rest[a]);
        const t = (axis[0]*offset[0]+axis[1]*offset[1]) / (axis[0]**2+axis[1]**2);
        p = add(rest[a],mul(axis,clamp(t,0,1)));
    }
    if (rest.some(q => distance(q,p)<.001)) throw new EditorError("duplicateNode");
    remap(project,part,[...rest,p],rest.map((_,i) => i));
    // Split incident faces locally. Other islands and manually placed diagonals stay intact.
    if (!side) {
        part.triangles = part.triangles.flatMap(face => face === hit.ids
            ? edges(face).map(([a,b]) => [a,b,index]) : [face]);
        return index;
    }
    const id = edgeId(...side);
    for (const loop of part.contours) {
        const i = edges(loop).findIndex(e => edgeId(...e) === id);
        if (i < 0) continue;
        loop.splice(i+1,0,index);
        part.nodes[index].corner = true;
    }
    part.constraints = part.constraints.flatMap(([a,b]) => edgeId(a,b) === id ? [[a,index],[index,b]] : [[a,b]]);
    part.triangles = part.triangles.flatMap(face => {
        const i = edges(face).findIndex(e => edgeId(...e) === id);
        if (i < 0) return [face];
        const a = face[i], b = face[(i+1)%3], c = face[(i+2)%3];
        return [[a,index,c],[index,b,c]];
    });
    return index;
}

export function removeNodes(project, part, selected) {
    const keep = part.nodes.flatMap((n,i) => n.corner || !selected.has(i) ? [i] : []);
    if (keep.length < 4 || keep.length === part.nodes.length) throw new EditorError("removeNode");
    remap(project,part,keep.map(i => part.nodes[i].rest),keep);
    part.constraints = part.constraints.filter(pair => pair.every(i => keep.includes(i))).map(pair => pair.map(i => keep.indexOf(i)));
    part.contours = part.contours.map(loop => loop.map(i => keep.indexOf(i)));
    retessellate(part);
}

function ribbon(points, width) {
    const half = Math.max(2.5,width/.8);
    const box = bounds(points);
    // A stroke shorter than its padding can fold the offset sides back over
    // themselves. Enclose the whole mark and its round caps in a small cage.
    if (Math.max(box.width,box.height)<half) {
        const l = box.left-half, r = box.right+half, t = box.top-half, b = box.bottom+half;
        return [[l,t],[r,t],[r,b],[l,b]];
    }
    const normals = points.map((_,i) => {
        const [x,y] = sub(points[Math.min(points.length-1,i+1)],points[Math.max(0,i-1)]);
        return mul([-y,x],half/Math.max(.001,Math.hypot(x,y)));
    });
    return [...points.map((p,i) => add(p,normals[i])),...points.map((p,i) => sub(p,normals[i])).reverse()];
}

function simplifyLoop(points, tolerance) {
    const ring = points.slice();
    if (same(ring[0],ring[ring.length-1])) ring.pop();
    let pivot = 1;
    for (let i = 2; i < ring.length; i++)
        if (distance(ring[0],ring[i]) > distance(ring[0],ring[pivot])) pivot = i;
    const kept = new Set([0,pivot]);
    const pending = [[0,pivot],[pivot,ring.length]];
    ring.push(ring[0]);
    while (pending.length) {
        const [a,b] = pending.pop();
        let far = tolerance, split = -1;
        for (let i = a+1; i < b; i++) {
            const d = segmentDistance(ring[i],ring[a],ring[b]);
            if (d > far) { far = d; split = i; }
        }
        if (split >= 0) {
            kept.add(split);
            pending.push([a,split],[split,b]);
        }
    }
    return ring.filter((_,i) => kept.has(i));
}

// A desktop contour may visit a node only once. Split a self-crossing walk
// into simple rings at shared vertices before enforcing its edges.
function rings(walk) {
    const stack = [], result = [];
    for (const id of [...walk,walk[0]]) {
        const index = stack.indexOf(id);
        if (index >= 0) {
            const loop = stack.splice(index);
            if (loop.length >= 3) result.push(loop);
        }
        stack.push(id);
    }
    return result;
}

function splitBoundaries(loops, lines, rest, vertex) {
    const segments = [...loops.flatMap(edges),...lines];
    for (let i = 0; i < segments.length; i++) {
        const [a,b] = segments[i], ab = sub(b,a);
        for (let j = 0; j < i; j++) {
            const [c,d] = segments[j], cd = sub(d,c);
            const det = cross(ab,cd);
            if (Math.abs(det)<1e-10) continue;
            const t = cross(sub(c,a),cd)/det, u = cross(sub(c,a),ab)/det;
            if (t>0 && t<1 && u>0 && u<1) vertex(add(a,mul(ab,t)));
        }
    }
    const chain = ([a,b]) => rest.map((_,i) => i)
        .filter(i => segmentDistance(rest[i],a,b)<.0001)
        .sort((i,j) => distance(rest[i],a)-distance(rest[j],a));
    const contours = loops.flatMap(loop => rings(edges(loop).flatMap(e => chain(e).slice(0,-1))));
    const constraints = lines.flatMap(e => {
        const ids = chain(e);
        return ids.slice(1).map((id,i) => [ids[i],id]);
    });
    return {contours,constraints};
}

export function rebuild(project, part) {
    const loops = part.contours.length ? part.contours.map(loop => loop.map(i => part.nodes[i].rest)) : part.paths.map(path => {
        const shape = path.closed ? path.points : ribbon(path.points,part.style.width);
        let tolerance = 1.5, loop = simplifyLoop(shape,tolerance);
        while (loop.length > 80) loop = simplifyLoop(shape,tolerance *= 1.35);
        if (loop.length < 3) loop = simplifyLoop(shape,.0001);
        return loop;
    }).filter(loop => loop.length >= 3);
    const rest = [];
    function vertex(point) {
        const i = rest.findIndex(q => same(q,point));
        if (i >= 0) return i;
        if (rest.length >= 256) throw new EditorError("nodeLimit");
        return rest.push(point)-1;
    }
    for (const loop of loops) loop.forEach(vertex);
    if (!rest.length) throw new EditorError("rebuildContour");
    const inside = p => loops.some(loop => insideLoop(loop,p));
    const outline = loops.flatMap(edges);
    const lines = part.constraints.map(pair => pair.map(i => part.nodes[i].rest))
        .filter(ends => ends.every(p => inside(p) || outline.some(e => segmentDistance(p,...e)<.0001)));
    for (const line of lines) line.forEach(vertex);
    const {contours,constraints} = splitBoundaries(loops,lines,rest,vertex);
    if (!contours.length || contours.length>32) throw new EditorError("rebuildContour");
    const box = bounds(rest), spacing = Math.max(box.width,box.height)/5;
    const nx = Math.ceil(box.width/spacing), ny = Math.ceil(box.height/spacing);
    for (let y = 0; y < ny; y++) {
        for (let x = 0; x < nx && rest.length < 250; x++) {
            const p = [box.left+(x+.5)*box.width/nx,box.top+(y+.5)*box.height/ny];
            if (!inside(p) || outline.some(e => segmentDistance(p,...e)<spacing*.22)) continue;
            if (constraints.some(([a,b]) => segmentDistance(p,rest[a],rest[b]) < .001)) continue;
            vertex(p);
        }
    }
    remap(project,part,rest);
    for (const i of contours.flat()) part.nodes[i].corner = true;
    part.constraints = constraints;
    part.contours = contours;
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
