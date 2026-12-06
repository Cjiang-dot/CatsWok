import {EditorError} from "./errors.mjs";

export const clamp = (n, lo, hi) => Math.min(hi, Math.max(lo, n));
export const add = (a, b) => [a[0] + b[0], a[1] + b[1]];
export const sub = (a, b) => [a[0] - b[0], a[1] - b[1]];
export const mul = (a, s) => [a[0] * s, a[1] * s];
export const mix = (a, b, t) => add(a, mul(sub(b, a), t));
export const distance = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
export const cross = (a, b) => a[0] * b[1] - a[1] * b[0];
export const turn = (a, b, c) => cross(sub(b, a), sub(c, a));
export const smooth = t => t * t * (3 - 2 * t);
export const grid = Array.from({length: 9}, (_, i) => [i % 3 - 1, Math.floor(i / 3) - 1]);
export const same = (a, b) => distance(a, b) < 0.0001;
export const gridIndex = angle => grid.findIndex(p => same(p, angle));
export const nearest = ([x, y]) => 4 + Math.sign(x) * Math.round(Math.abs(x)) + 3 * Math.sign(y) * Math.round(Math.abs(y));
export const zero = () => [0, 0];

export function bounds(points) {
    let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity;
    for (const [x, y] of points) {
        left = Math.min(left, x);
        top = Math.min(top, y);
        right = Math.max(right, x);
        bottom = Math.max(bottom, y);
    }
    return {left, top, right, bottom, width: right - left, height: bottom - top};
}

export function cell([x, y]) {
    const col = x >= 0 ? 1 : 0, row = y >= 0 ? 1 : 0;
    const u = smooth(x + 1 - col), v = smooth(y + 1 - row);
    const i = row * 3 + col;
    return {i, u, v, weights: [[i, (1-u)*(1-v)], [i+1, u*(1-v)], [i+3, (1-u)*v], [i+4, u*v]]};
}

// Match the desktop editor's clamped fallback for points just outside the mesh.
export function locate(points, triangles, p) {
    let best = -Infinity, ids, weights;
    for (const triangle of triangles) {
        const [a, b, c] = triangle.map(i => points[i]);
        const area = turn(a, b, c);
        if (Math.abs(area) < 1e-9) continue;
        const v = turn(a, p, c) / area, w = turn(a, b, p) / area;
        const u = 1 - v - w, score = Math.min(u, v, w);
        if (score > best) {
            best = score;
            ids = triangle;
            weights = [u, v, w];
        }
        if (score >= -0.0001) break;
    }
    if (!ids) throw new EditorError("badTriangle");
    if (best < -0.0001) {
        const positive = weights.map(w => Math.max(0, w));
        const sum = positive.reduce((a, b) => a + b);
        weights = positive.map(w => w / sum);
    }
    return {ids, weights, inside: best >= -0.0001};
}

export function weighted(values, {ids, weights}) {
    let x = 0, y = 0;
    for (let i = 0; i < ids.length; i++) {
        const p = values[ids[i]];
        x += weights[i] * p[0];
        y += weights[i] * p[1];
    }
    return [x, y];
}

export const edgeId = (a, b) => a < b ? a + "/" + b : b + "/" + a;
export const edges = face => face.map((a, i) => [a, face[(i + 1) % face.length]]);

// Incremental Delaunay triangulation. Use a stable insertion order for co-circular view keys.
export function triangulate(input) {
    const box = bounds(input), r = Math.max(1, box.width, box.height);
    const x = box.left + box.width / 2, y = box.top + box.height / 2, n = input.length;
    const points = [...input, [x-32*r, y-20*r], [x+32*r, y-20*r], [x, y+32*r]];
    let triangles = [[n, n+1, n+2]];
    const squared = ([a,b]) => a*a + b*b;
    for (let i = 0; i < n; i++) {
        const boundary = new Map();
        triangles = triangles.filter(face => {
            const [a,b,c] = face.map(j => sub(points[j], points[i]));
            const u = squared(a)*cross(b,c), v = squared(b)*cross(a,c), w = squared(c)*cross(a,b);
            if (u-v+w <= 1e-11*(Math.abs(u)+Math.abs(v)+Math.abs(w)+1)) return true;
            for (const edge of edges(face)) {
                const id = edgeId(...edge);
                if (!boundary.delete(id)) boundary.set(id, edge);
            }
            return false;
        });
        for (const [a,b] of boundary.values()) {
            const area = turn(points[a], points[b], points[i]);
            if (Math.abs(area) > 1e-9) triangles.push(area > 0 ? [a,b,i] : [b,a,i]);
        }
    }
    return triangles.filter(face => face.every(i => i < n));
}

function intersects(a, b, c, d) {
    return turn(a,b,c)*turn(a,b,d) < 0 && turn(c,d,a)*turn(c,d,b) < 0;
}

export function constrain(points, faces, a, b, protectedEdges = new Set()) {
    if (a === b) return false;
    const deferred = new Map();
    for (let step = 1; step <= faces.length*2+1; step++) {
        if (faces.some(f => f.includes(a) && f.includes(b))) return true;
        let best;
        for (const face of faces) {
            for (const [u,v] of edges(face)) {
                if (protectedEdges.has(edgeId(u,v)) || !intersects(points[a],points[b],points[u],points[v])) continue;
                const other = faces.find(f => f !== face && f.includes(u) && f.includes(v));
                if (!other) continue;
                const c = face.find(i => i !== u && i !== v);
                const d = other.find(i => i !== u && i !== v);
                if (!intersects(points[c],points[d],points[u],points[v])) continue;
                // Prefer a diagonal that clears the segment. Otherwise put the new
                // crossing at the back of the queue so we don't immediately undo the flip.
                const rank = intersects(points[a],points[b],points[c],points[d]) ? deferred.get(edgeId(u,v)) ?? 0 : -1;
                if (!best || rank < best.rank) best = {face,other,u,v,c,d,rank};
                if (rank < 0) break;
            }
            if (best?.rank < 0) break;
        }
        if (!best) break;
        const {face,other,u,v,c,d} = best;
        faces[faces.indexOf(face)] = [c,d,v];
        faces[faces.indexOf(other)] = [d,c,u];
        deferred.set(edgeId(c,d),step);
    }
    return false;
}

export function insideLoop(points, [x, y]) {
    let inside = false;
    for (let i = 0, j = points.length - 1; i < points.length; j = i++) {
        const [a,b] = points[i], [c,d] = points[j];
        if ((b > y) !== (d > y) && x < (c-a)*(y-b)/(d-b)+a) inside = !inside;
    }
    return inside;
}

export function segmentDistance(p, a, b) {
    const [dx,dy] = sub(b,a), [x,y] = sub(p,a);
    const t = clamp((x*dx+y*dy) / Math.max(1e-10,dx*dx+dy*dy),0,1);
    return distance(p, mix(a,b,t));
}
