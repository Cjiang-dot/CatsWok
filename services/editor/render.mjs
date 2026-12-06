import {bounds, clamp, mix, nearest} from "./geometry.mjs";
import {GROUP, MASK} from "./project.mjs";
import {frame, pose, paths} from "./pose.mjs";

export const hex = n => "#" + n.toString(16).padStart(6,"0");
const lerp = (a,b,t) => a+(b-a)*t;
const channels = n => [n>>>16&255,n>>>8&255,n&255,n>>>24];

function blend(a,b,t) {
    if (t === 0 || t === 1 || a.kind !== b.kind || a.stops.length !== b.stops.length) return t < .5 ? a : b;
    return {
        kind:a.kind, start:mix(a.start,b.start,t), end:mix(a.end,b.end,t), focus:mix(a.focus,b.focus,t),
        width:lerp(a.width,b.width,t),
        stops:a.stops.map(([pos,color],i) => {
            const [next,other] = b.stops[i];
            let argb = 0;
            for (const shift of [0,8,16,24])
                argb |= Math.round(lerp(color>>>shift&255,other>>>shift&255,t)) << shift;
            return [lerp(pos,next,t),argb>>>0];
        })
    };
}

function material(ctx, part, cell, box) {
    const s = part.style;
    if (!part.captured) return {fill:hex(s.fill),stroke:hex(s.stroke),width:s.width};
    const samples = part.paintSamples, {i,u,v} = cell;
    const paint = blend(blend(samples[i],samples[i+1],u),blend(samples[i+3],samples[i+4],u),v);
    const base = channels(samples[4].stops[0][1]);
    function color(argb, tint) {
        const source = channels(argb);
        const rgb = channels(tint).slice(0,3).map((n,j) => clamp(source[j]+n-base[j],0,255));
        return "rgba(" + rgb.join(",") + "," + source[3]/255 + ")";
    }
    const xy = ([x,y]) => [box.left+x*box.width,box.top+y*box.height];
    let fill = color(paint.stops[0][1],s.fill), ellipse;
    if (paint.kind && s.hasFill) {
        const from = xy(paint.start);
        if (paint.kind === 1) {
            fill = ctx.createLinearGradient(...from,...xy(paint.end));
        } else {
            // Canvas resolves gradient coordinates at fill time. Paint in a unit ellipse
            // and invert that transform on the outline so the silhouette stays in place.
            const rx = Math.max(.001,box.width/2), ry = Math.max(.001,box.height/2);
            ellipse = new DOMMatrix([rx,0,0,ry,box.left+rx,box.top+ry]);
            const x = 2*paint.start[0]-1, y = 2*paint.start[1]-1;
            const distance = Math.hypot(x,y), shrink = .999/Math.max(.999,distance);
            const focus = clamp((paint.focus[0]+paint.focus[1])/2,0,.999-distance*shrink);
            fill = ctx.createRadialGradient(x*shrink,y*shrink,Math.max(0,focus),0,0,1);
        }
        for (const [stop,argb] of paint.stops) fill.addColorStop(stop,color(argb,s.fill));
    }
    const width = samples[4].width > 0 ? paint.width*s.width/samples[4].width : s.width;
    return {fill,stroke:color(paint.stops[0][1],s.stroke),width,ellipse};
}

function shape(part, view) {
    const posed = pose(part,view), contours = paths(part,posed);
    const path = new Path2D();
    for (const line of contours) {
        path.moveTo(...line.points[0]);
        for (let i = 1; i < line.points.length; i++) path.lineTo(...line.points[i]);
        if (line.closed) path.closePath();
    }
    return {part, path, nodes:posed.nodes, rule:part.winding ? "nonzero" : "evenodd",
        box:bounds(contours.flatMap(line => line.points)), clip:part.clipSamples[nearest(view.angle)]};
}

function paint(ctx, item, view, strokeOnly = false) {
    const {part,path,rule,box} = item;
    const {fill,stroke,width,ellipse} = material(ctx,part,view.cell,box);
    ctx.globalAlpha = part.style.alpha;
    if (part.style.hasFill && !strokeOnly) {
        ctx.fillStyle = fill;
        if (ellipse) {
            const unit = new Path2D();
            unit.addPath(path,ellipse.inverse());
            ctx.save();
            ctx.transform(ellipse.a,0,0,ellipse.d,ellipse.e,ellipse.f);
            ctx.fill(unit,rule);
            ctx.restore();
        } else ctx.fill(path,rule);
    }
    if (part.style.hasStroke && width > 0) {
        ctx.strokeStyle = stroke;
        ctx.lineWidth = width;
        ctx.lineJoin = ctx.lineCap = "round";
        ctx.stroke(path);
    }
    ctx.globalAlpha = 1;
}

const scratch = new WeakMap();
function surface(ctx, index) {
    if (!scratch.has(ctx)) scratch.set(ctx,[]);
    const pool = scratch.get(ctx);
    let out = pool[index];
    if (!out) {
        out = document.createElement("canvas").getContext("2d");
        // Bound retained memory for documents with many compound masks.
        if (index < 6) pool[index] = out;
    }
    const {canvas} = out;
    if (canvas.width !== ctx.canvas.width) canvas.width = ctx.canvas.width;
    if (canvas.height !== ctx.canvas.height) canvas.height = ctx.canvas.height;
    out.resetTransform();
    out.globalAlpha = 1;
    out.globalCompositeOperation = "source-over";
    out.clearRect(0,0,canvas.width,canvas.height);
    return out;
}

// The common clip is an intersection or a cutout. Keep it as a vector clip.
// Compound unions and XOR use an alpha mask with the same backing scale as the canvas.
function clipper(ctx, clips, get) {
    const matrix = ctx.getTransform(), cache = new Map();
    const empties = new Map();
    let nextSurface = 1;
    function empty(i) {
        if (i < 0) return false;
        if (empties.has(i)) return empties.get(i);
        const c = clips[i];
        let result = c.op === 1;
        if (c.op === 3) result = empty(c.left) || empty(c.right);
        if (c.op === 4 || c.op === 5) result = empty(c.left) && empty(c.right);
        if (c.op === 6) result = empty(c.left);
        if (c.op === 7) result = empty(c.right);
        empties.set(i,result);
        return result;
    }
    const pathContains = (shape,x,y) => ctx.isPointInPath(shape.path,x,y,shape.rule);
    function contains(i,x,y) {
        if (i < 0) return true;
        const c = clips[i];
        if (c.op < 2) return c.op === 0;
        if (c.op === 2) return pathContains(get(c.mask),x,y);
        const a = contains(c.left,x,y), b = contains(c.right,x,y);
        return [a && b,a || b,a !== b,a && !b,b && !a][c.op-3];
    }
    function mask(i) {
        if (cache.has(i)) return cache.get(i);
        const out = surface(ctx,nextSurface++), c = clips[i];
        if (c.op === 0) out.fillRect(0,0,out.canvas.width,out.canvas.height);
        if (c.op === 2) {
            const m = get(c.mask);
            out.setTransform(matrix);
            out.fill(m.path,m.rule);
        }
        if (c.op >= 3) {
            out.drawImage(mask(c.left),0,0);
            out.globalCompositeOperation = ["destination-in","source-over","xor","destination-out","source-out"][c.op-3];
            out.drawImage(mask(c.right),0,0);
        }
        cache.set(i,out.canvas);
        return out.canvas;
    }
    function clip(i) {
        if (i < 0 || clips[i].op === 0) return true;
        const c = clips[i];
        if (c.op === 2) {
            const m = get(c.mask);
            ctx.clip(m.path,m.rule);
            return true;
        }
        if (c.op === 3) return clip(c.left) && clip(c.right);
        if (c.op === 6 && clips[c.right].op === 2 && clip(c.left)) {
            const m = get(clips[c.right].mask);
            if (m.rule !== "evenodd") return false;
            const inverse = new Path2D(m.path);
            inverse.rect(-100000,-100000,200000,200000);
            ctx.clip(inverse,"evenodd");
            return true;
        }
        return false;
    }
    function draw(item,view) {
        if (empty(item.clip)) return;
        ctx.save();
        if (clip(item.clip)) {
            paint(ctx,item,view);
            ctx.restore();
            return;
        }
        ctx.restore();
        const layer = surface(ctx,0);
        layer.setTransform(matrix);
        paint(layer,item,view);
        layer.resetTransform();
        layer.globalCompositeOperation = "destination-in";
        layer.drawImage(mask(item.clip),0,0);
        ctx.save();
        ctx.resetTransform();
        ctx.drawImage(layer.canvas,0,0);
        ctx.restore();
    }
    return {draw,contains};
}

export function draw(ctx, project, view, options = {}) {
    const items = new Map();
    function get(id) {
        if (!items.has(id)) items.set(id,shape(project.parts.find(p => p.id === id),view));
        return items.get(id);
    }
    const visible = project.parts.filter(p => p.role !== GROUP && p.role !== MASK &&
        view.states.get(p.id).visible && !(options.showCat === false && p.parent === "preview_cat"));
    visible.sort((a,b) => view.states.get(a.id).order-view.states.get(b.id).order);
    const ordered = visible.map(p => get(p.id));
    const clips = clipper(ctx,project.asset.clips,get);
    if (project.asset.vector) {
        for (const item of ordered) clips.draw(item,view);
    } else {
        drawHood(ctx,ordered,view,options);
    }
    const matrix = ctx.getTransform();
    function pick(x,y,eligible) {
        ctx.save();
        ctx.resetTransform();
        try {
            for (let i = ordered.length-1; i >= 0; i--) {
                const item = ordered[i], s = item.part.style;
                if (!eligible(item.part) || !clips.contains(item.clip,x,y)) continue;
                const dpr = options.pixelRatio ?? globalThis.devicePixelRatio ?? 1;
                ctx.lineWidth = Math.max(s.width,6*dpr/Math.hypot(matrix.a,matrix.b));
                if ((s.hasFill && ctx.isPointInPath(item.path,x,y,item.rule)) ||
                    (s.hasStroke && ctx.isPointInStroke(item.path,x,y))) return item.part;
            }
        } finally { ctx.restore(); }
        return null;
    }
    return {get,pick};
}

function drawHood(ctx, items, view, options) {
    const outer = items.find(i => i.part.role === 0), opening = items.find(i => i.part.role === 2);
    if (options.showCat !== false && options.model) {
        ctx.save();
        const bust = new Path2D(opening?.path);
        bust.rect(127,140,128,94);
        ctx.clip(bust);
        draw(ctx,options.model,frame(options.model,view.angle));
        ctx.restore();
    }
    const shell = new Path2D(outer?.path);
    if (opening) shell.addPath(opening.path);
    if (outer?.part.style.hasFill) {
        ctx.save();
        ctx.globalAlpha = outer.part.style.alpha;
        ctx.fillStyle = hex(outer.part.style.fill);
        ctx.fill(shell,"evenodd");
        ctx.restore();
    }
    for (const item of items) {
        if (item === outer) continue;
        ctx.save();
        if (item.part.role === 1 || item.part.clip) ctx.clip(shell,"evenodd");
        paint(ctx,item,view,item === opening);
        ctx.restore();
    }
    if (outer) paint(ctx,outer,view,true);
}

export function fit(ctx, asset, width, height, margin = 0) {
    const scale = Math.min((width-2*margin)/asset.size[0],(height-2*margin)/asset.size[1]);
    ctx.translate(width/2,height/2);
    ctx.scale(scale,scale);
    ctx.translate(-asset.center[0],-asset.center[1]);
}
