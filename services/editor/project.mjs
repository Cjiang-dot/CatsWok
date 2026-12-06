import {edges, edgeId, grid, same, turn} from "./geometry.mjs";
import {asError, EditorError} from "./errors.mjs";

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
    if (!condition) throw new EditorError(field);
}

function list(array, field, min = 0, max = 100000) {
    check(Array.isArray(array) && array.length >= min && array.length <= max, field);
    return array;
}

function number(v, lo, hi, field, integer = false) {
    check(Number.isFinite(v) && v >= lo && v <= hi && (!integer || Number.isInteger(v)), field);
}

function point(p, limit = 100000) {
    for (const v of list(p, "badPoint", 2, 2)) number(v, -limit, limit, "badPoint");
}
function points(values, count) {
    for (const p of list(values, "badPose", count, count)) point(p);
}

function ids(items) {
    const result = new Map();
    for (const item of items) {
        check(typeof item.id === "string" && item.id && !result.has(item.id), "badId");
        check(typeof item.name === "string", "badName");
        result.set(item.id, item);
    }
    return result;
}

function upgrade(p) {
    const version = p.version;
    number(version, 1, 5, "badVersion", true);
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
    number(p.binding, 0, PLANE, "badLayer", true);
    number(p.role, 0, MASK, "badLayer", true);
    check(!p.parent || (parts.get(p.parent)?.role === GROUP && p.role !== GROUP), "badLayer");
    check(p.role !== GROUP || p.binding === PLANE, "badLayer");
    for (const flag of [p.visible,p.locked,p.clip,p.mirror,p.collapsed,p.captured,p.winding,p.style.hasFill,p.style.hasStroke])
        check(typeof flag === "boolean", "badLayer");
    for (const color of [p.style.fill,p.style.stroke]) number(color,0,0xffffff,"badStyle",true);
    number(p.style.alpha,0,1,"badStyle");
    number(p.style.width,0,40,"badStyle");
    for (const path of list(p.paths,"badPath",1,32)) {
        check(typeof path.closed === "boolean","badPath");
        for (const v of list(path.points,"badPath",path.closed ? 3 : 2,12000)) point(v);
    }
    for (const node of list(p.nodes,"badNodes",4,256)) {
        point(node.rest);
        point(node.setup);
        points(node.pose,9);
        check(typeof node.corner === "boolean","badNodes");
    }
    const count = p.nodes.length;
    const index = i => number(i,0,count-1,"badTriangle",true);
    const sides = new Set();
    for (const face of list(p.triangles,"badTriangle",1,1024)) {
        list(face,"badTriangle",3,3).forEach(index);
        check(Math.abs(turn(...face.map(i => p.nodes[i].rest))) >= 1e-5,"badTriangle");
        for (const edge of edges(face)) sides.add(edgeId(...edge));
    }
    for (const edge of list(p.constraints,"badEdge",0,1024)) {
        list(edge,"badEdge",2,2).forEach(index);
        check(sides.has(edgeId(...edge)),"badEdge");
    }
    for (const loop of list(p.contours,"badContour",0,32)) {
        list(loop,"badContour",3,256).forEach(index);
        check(new Set(loop).size === loop.length && loop.every(i => p.nodes[i].corner),"badContour");
        for (const edge of edges(loop)) check(sides.has(edgeId(...edge)),"badContour");
    }
    for (const i of list(p.viewBasis,"badPose",9,9)) number(i,0,8,"badPose",true);
    for (const k of list(p.angleKeys,"badPose",0,128)) {
        point(k.angle,1);
        point(k.projection,1);
        number(k.order,-10000,10000,"badOrder",true);
        check(p.angleKeys.find(other => same(other.angle,k.angle)) === k,"badPose");
        if (list(k.offsets,"badPose").length) points(k.offsets,count);
    }
    if (list(p.boneWeights,"badWeights").length) {
        check(p.boneWeights.length === count,"badWeights");
        for (const row of p.boneWeights) {
            const seen = new Set();
            let total = 0;
            for (const influence of list(row,"badWeights",0,16)) {
                check(bones.has(influence.bone) && !seen.has(influence.bone),"badWeights");
                seen.add(influence.bone);
                number(influence.weight,0,1,"badWeights");
                total += influence.weight;
            }
            check(!row.length || Math.abs(1-total) < 0.0002,"badWeights");
        }
    }
    for (const i of list(p.clipSamples,"badMask",9,9)) number(i,-1,clipCount-1,"badMask",true);
    const samples = p.captured ? 9 : 0;
    for (const paint of list(p.paintSamples,"badPaint",samples,samples)) {
        number(paint.kind,0,2,"badPaint",true);
        point(paint.start);
        point(paint.end);
        point(paint.focus);
        number(paint.width,0,100,"badStyle");
        let previous = 0;
        for (const [position,color] of list(paint.stops,"badPaint",1,16)) {
            number(position,previous,1,"badPaint");
            number(color,0,0xffffffff,"badPaint",true);
            previous = position;
        }
    }
}

function validateClips(clips, parts) {
    const done = new Set();
    function visit(i, depth) {
        number(i,0,clips.length-1,"badMask",true);
        if (done.has(i)) return;
        check(depth <= 64,"badMask");
        const c = clips[i];
        number(c.op,0,7,"badMask",true);
        if (c.op === 2) check(parts.get(c.mask)?.role === MASK,"badMask");
        if (c.op >= 3) {
            visit(c.left,depth+1);
            visit(c.right,depth+1);
        }
        done.add(i);
    }
    clips.forEach((_,i) => visit(i,0));
}

function validateAnimation(clip, parts, bones) {
    number(clip.duration,0.1,120,"badDuration");
    number(clip.fps,1,120,"badFps",true);
    check(typeof clip.loop === "boolean","badClip");
    function keys(values, type, target) {
        let previous = -1;
        for (const k of list(values,"badClip",0,2048)) {
            number(k.time,0,clip.duration,"badTime");
            check(k.time > previous,"badTime");
            previous = k.time;
            if (type === "views") point(k.angle,1);
            if (type === "deforms") points(k.offsets,target.nodes.length);
            if (type === "bones") {
                point(k.translation);
                number(k.rotation,-36000,36000,"badBone");
                point(k.scale,20);
                check(k.scale.every(v => v >= .05),"badBone");
            }
            if (type === "layers") {
                number(k.order,-10000,10000,"badOrder",true);
                check(typeof k.visible === "boolean","badClip");
            } else {
                number(k.curve.type,0,2,"badCurve",true);
                const {c1,c2} = k.curve;
                point(c1);
                point(c2);
                number(c1[0],0,c2[0],"badCurve");
                number(c2[0],0,1,"badCurve");
                for (const c of [c1,c2]) number(c[1],-2,3,"badCurve");
            }
        }
    }
    keys(clip.views,"views");
    for (const type of ["bones","layers","deforms"]) {
        const seen = new Set();
        for (const track of list(clip[type],"badClip")) {
            const id = type === "bones" ? track.bone : track.part;
            const target = (type === "bones" ? bones : parts).get(id);
            check(target && !seen.has(id),"badClip");
            seen.add(id);
            keys(track.keys,type,target);
        }
    }
}

export function validate(p) {
    check(p.format === "CatKitchenMesh" && p.version === 5,"badFormat");
    check(typeof p.name === "string","badName");
    check(typeof p.asset?.vector === "boolean","badProject");
    number(p.skin,0,4,"badCanvas",true);
    point(p.asset.center);
    point(p.asset.size,10000);
    check(p.asset.size.every(v => v >= 1),"badCanvas");
    for (const view of list(p.monitors,"badCanvas",9,9)) point(view,1);
    const parts = ids(list(p.parts,"badParts",1,512));
    const bones = ids(list(p.bones,"badBone",0,64));
    for (const b of p.bones) {
        point(b.position);
        number(b.rotation,-36000,36000,"badBone");
        number(b.length,1,2000,"badBone");
        if (b.physics) {
            check(typeof b.physics.anchored === "boolean","badSpring");
            number(b.physics.stiffness,0,5000,"badSpring");
            number(b.physics.damping,0,500,"badSpring");
            number(b.physics.maxAngle,0,180,"badSpring");
            number(b.physics.drive,-10,10,"badSpring");
        }
        let parent = b.parent;
        const seen = new Set([b.id]);
        while (parent) {
            check(bones.has(parent) && !seen.has(parent),"badBone");
            seen.add(parent);
            parent = bones.get(parent).parent;
        }
    }
    validateClips(list(p.asset.clips,"badMask",0,16384),parts);
    let total = 0;
    for (const part of p.parts) {
        try { validatePart(part,parts,bones,p.asset.clips.length); }
        catch (e) { throw new EditorError("inLayer",part.name,asError(e,"badLayer")); }
        for (const path of part.paths) total += path.points.length;
    }
    check(total <= 100000,"badPath");
    ids(list(p.animations,"badClip",0,32));
    for (const clip of p.animations) {
        try { validateAnimation(clip,parts,bones); }
        catch (e) { throw new EditorError("inClip",clip.name,asError(e,"badClip")); }
    }
    return p;
}

export function parseProject(text) {
    check(new TextEncoder().encode(text).length <= maxBytes,"tooLarge");
    let p;
    try { p = JSON.parse(text.replace(/^\uFEFF/,"")); }
    catch (e) { throw asError(e,"badJson"); }
    check(p?.format === "CatKitchenMesh","badFormat");
    try {
        upgrade(p);
        return validate(p);
    } catch (e) { throw asError(e,"badProject"); }
}

export function serialize(p) {
    const text = JSON.stringify(validate(p)) + "\n";
    check(new TextEncoder().encode(text).length <= maxBytes,"tooLarge");
    return text;
}
