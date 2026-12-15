import {t} from "./language.mjs";
import {EditorError} from "./errors.mjs";
import {$, el, status, report} from "./ui.mjs";
import {add, sub, mul, distance, clamp, bounds, same} from "./geometry.mjs";
import {locked} from "./project.mjs";
import {connect, insertNode, moveNodes, influence, deformation, dragProject} from "./mesh.mjs";
import {draw, fit} from "./render.mjs";
import {transform, inverse, radians, atTime, sample, neutral} from "./motion.mjs";
import {putFrame} from "./animation.mjs";
import {views} from "./files.mjs";

function context(canvas) {
    const rect = canvas.getBoundingClientRect(), d = window.devicePixelRatio || 1;
    const w = Math.max(1,Math.round(rect.width*d)), h = Math.max(1,Math.round(rect.height*d));
    if (canvas.width !== w) canvas.width = w;
    if (canvas.height !== h) canvas.height = h;
    const ctx = canvas.getContext("2d");
    ctx.resetTransform();
    ctx.clearRect(0,0,w,h);
    ctx.scale(d,d);
    return {ctx,w:rect.width,h:rect.height};
}
function local(e, canvas) {
    const box = canvas.getBoundingClientRect();
    return [e.clientX-box.left,e.clientY-box.top];
}
function dot(ctx, p, radius, fill, stroke) {
    ctx.beginPath();
    ctx.arc(...p,radius,0,Math.PI*2);
    ctx.fillStyle = fill;
    ctx.fill();
    ctx.strokeStyle = stroke;
    ctx.stroke();
}
function mesh(ctx, s, nodes, scale) {
    ctx.lineWidth = 1/scale;
    ctx.beginPath();
    for (const [a,b,c] of s.part.triangles) {
        ctx.moveTo(...nodes[a]); ctx.lineTo(...nodes[b]); ctx.lineTo(...nodes[c]); ctx.closePath();
    }
    ctx.strokeStyle = "rgba(45,108,162,.52)";
    ctx.stroke();
    ctx.strokeStyle = "#1f5a8c";
    ctx.lineWidth = 1.4/scale;
    for (const [a,b] of s.part.constraints) {
        ctx.beginPath(); ctx.moveTo(...nodes[a]); ctx.lineTo(...nodes[b]); ctx.stroke();
    }
    const weights = s.soft && s.nodes.size ? influence(s.part,nodes,s.nodes,s.radius) : null;
    if (weights) {
        ctx.save();
        ctx.strokeStyle = "rgba(196,91,44,.55)";
        ctx.setLineDash([5/scale,4/scale]);
        for (const i of s.nodes) {
            ctx.beginPath();
            ctx.arc(...nodes[i],s.radius,0,2*Math.PI);
            ctx.stroke();
        }
        ctx.restore();
    }
    for (const [i,p] of nodes.entries()) {
        const selected = s.nodes.has(i);
        const weight = weights?.[i] ?? 0;
        const tint = weight ? "hsl(" + (210-188*weight) + " 78% " + (64-10*weight) + "%)" : "#fffdf8";
        const fill = selected ? "#d65a28" : tint;
        const stroke = selected ? "#fffdf8" : "#1f5a8c";
        const r = (selected ? 4.4 : 2.8)/scale;
        ctx.lineWidth = (selected ? 1.6 : 1.1)/scale;
        if (s.part.nodes[i].corner) {
            ctx.fillStyle = fill;
            ctx.strokeStyle = stroke;
            ctx.fillRect(p[0]-r,p[1]-r,2*r,2*r);
            ctx.strokeRect(p[0]-r,p[1]-r,2*r,2*r);
        } else dot(ctx,p,r,fill,stroke);
    }
}
function skeleton(ctx, s, view, scale) {
    for (const bone of s.project.bones) {
        const matrix = view.bones.get(bone.id).world;
        const a = transform(matrix,[0,0]), b = transform(matrix,[bone.length,0]);
        const active = bone.id === s.boneId;
        const color = active ? "#d65a28" : "#9c4371";
        ctx.beginPath();
        ctx.moveTo(...a); ctx.lineTo(...b);
        ctx.strokeStyle = "rgba(255,253,248,.9)";
        ctx.lineWidth = 4.8/scale;
        ctx.stroke();
        ctx.strokeStyle = color;
        ctx.lineWidth = 2.6/scale;
        ctx.stroke();
        ctx.lineWidth = 1.5/scale;
        dot(ctx,a,4.8/scale,color,"#fffdf8");
        dot(ctx,b,3/scale,color,"#fffdf8");
    }
}

export class Stage {
    canvas = $("canvas");
    drag = null;
    space = false;
    touches = new Map();
    pinch = null;
    pending = null;
    moveFrame = 0;
    previewFrame = 0;
    nextPreview = 0;

    constructor(session, changeAngle) {
        this.s = session;
        this.changeAngle = changeAngle;
        this.canvas.onpointerdown = e => {
            try { this.press(e); }
            catch (error) { this.cancelDrag(); report(error); }
        };
        this.canvas.onpointermove = e => this.queueMove(e);
        this.canvas.onpointerup = e => this.end(e,false);
        this.canvas.onpointercancel = e => this.end(e,true);
        this.canvas.onlostpointercapture = e => this.end(e,true);
        this.canvas.addEventListener("wheel",e => {
            e.preventDefault();
            if (this.drag || this.pinch) return;
            const unit = e.deltaMode === 1 ? 28 : e.deltaMode === 2 ? this.canvas.clientHeight : 1;
            const factor = Math.exp(-e.deltaY*unit*(e.ctrlKey ? .01 : .0015));
            if (e.altKey) {
                session.soft = true;
                session.radius = clamp(session.radius*factor,1,999);
                status(() => t.radius+" · "+Math.round(session.radius));
                this.draw();
            } else this.zoom(factor,local(e,this.canvas));
        },{passive:false});
        for (const [i,key] of views.entries()) {
            const button = el("button");
            button.dataset.view = i;
            const label = el("span","",t[key]);
            label.dataset.label = key;
            button.append(el("canvas"),label);
            button.onclick = () => changeAngle([...session.project.monitors[i]]);
            $("views").append(button);
        }
        this.wirePad($("pad"));
        let resizeFrame = 0;
        const resized = () => {
            if (resizeFrame) return;
            resizeFrame = requestAnimationFrame(() => {
                resizeFrame = 0;
                if (!session.project) return;
                this.draw();
                this.thumbnails();
            });
        };
        if (window.ResizeObserver) {
            const observer = new ResizeObserver(resized);
            for (const node of [$("stage"),$("views"),$("pad")]) observer.observe(node);
        } else window.addEventListener("resize",resized);
    }

    wirePad(pad) {
        let pointer = null, origin, pending, raf = 0;
        const angle = e => {
            const [x,y] = local(e,pad);
            const axis = (value,size) => clamp(2*(value-12)/(size-24)-1,-1,1);
            return [axis(x,pad.clientWidth),axis(y,pad.clientHeight)];
        };
        pad.onpointerdown = e => {
            if (pointer !== null || !this.s.project) return;
            pointer = e.pointerId;
            origin = this.s.angle;
            pad.setPointerCapture(pointer);
            this.changeAngle(angle(e),true,true);
        };
        pad.onpointermove = e => {
            if (pointer !== e.pointerId) return;
            pending = e;
            if (!raf) raf = requestAnimationFrame(() => {
                raf = 0;
                this.changeAngle(angle(pending),false,true);
            });
        };
        // One pad gesture writes one key and one undo entry, including the final position.
        pad.onpointerup = pad.onpointercancel = pad.onlostpointercapture = e => {
            if (pointer !== e.pointerId) return;
            pointer = null;
            cancelAnimationFrame(raf);
            raf = 0;
            if (e.type === "pointerup") this.changeAngle(angle(e),false);
            else {
                this.s.angle = origin;
                this.s.springs.jump();
                this.s.refresh(false);
            }
        };
    }

    thumbnails() {
        this.nextPreview = 0;
        if (!this.previewFrame) this.previewFrame = requestAnimationFrame(() => this.paintPreviews());
    }

    paintPreviews() {
        this.previewFrame = 0;
        const s = this.s;
        const views = $("views");
        if (!views.clientWidth) return;
        const end = Math.min(this.nextPreview+2,views.children.length);
        while (this.nextPreview < end) {
            const i = this.nextPreview++, button = views.children[i];
            const {ctx,w,h} = context(button.firstChild);
            fit(ctx,s.project.asset,w,h,3);
            draw(ctx,s.project,s.view(s.project.monitors[i],false),s.options);
        }
        if (this.nextPreview < views.children.length)
            this.previewFrame = requestAnimationFrame(() => this.paintPreviews());
    }

    pad() {
        const s = this.s;
        for (const [i,button] of [...$("views").children].entries()) {
            const active = same(s.angle,s.project.monitors[i]);
            button.classList.toggle("active",active);
            button.setAttribute("aria-pressed",active);
        }
        for (const [i,id] of ["x","y"].entries())
            if (document.activeElement !== $(id)) $(id).value = s.angle[i].toFixed(3);
        if (!$("pad").clientWidth) return;
        const {ctx,w,h} = context($("pad"));
        const screen = ([x,y]) => [12+(x+1)*(w-24)/2,12+(y+1)*(h-24)/2];
        ctx.lineWidth = 1;
        ctx.strokeStyle = "#d5cdc0";
        ctx.strokeRect(12,12,w-24,h-24);
        ctx.beginPath();
        ctx.moveTo(w/2,12); ctx.lineTo(w/2,h-12);
        ctx.moveTo(12,h/2); ctx.lineTo(w-12,h/2); ctx.stroke();
        for (const p of s.project.monitors) dot(ctx,screen(p),2.5,"#aba092","#faf8f3");
        for (const k of s.part.angleKeys) if (k.offsets.length) dot(ctx,screen(k.angle),3.2,"#a84b7a","#faf8f3");
        const p = screen(s.angle);
        ctx.strokeStyle = "rgba(196,91,44,.45)";
        ctx.setLineDash([3,4]); ctx.beginPath();
        ctx.moveTo(12,p[1]); ctx.lineTo(w-12,p[1]); ctx.moveTo(p[0],12); ctx.lineTo(p[0],h-12);
        ctx.stroke(); ctx.setLineDash([]);
        dot(ctx,p,8.5,"rgba(196,91,44,.16)","rgba(196,91,44,.32)");
        dot(ctx,p,4.6,"#c45b2c","#fffdf9");
    }

    draw() {
        const s = this.s;
        if (!s.project) return;
        this.pad();
        if (!this.canvas.clientWidth) return;
        const {ctx,w,h} = context(this.canvas);
        const asset = s.project.asset;
        const base = Math.min(Math.max(40,w-64)/asset.size[0],Math.max(40,h-112)/asset.size[1]);
        this.scale = base*s.zoom;
        this.center = [w/2,h/2+11];
        ctx.translate(...add(this.center,s.pan));
        ctx.scale(this.scale,this.scale);
        ctx.translate(...mul(asset.center,-1));
        const view = s.view();
        this.scene = draw(ctx,s.project,view,s.options);
        const item = this.scene.get(s.partId);
        this.positions = item.nodes;
        if (s.mesh && view.states.get(s.partId).visible) mesh(ctx,s,item.nodes,this.scale);
        if (s.tab === "rig") skeleton(ctx,s,view,this.scale);
        if (this.drag?.type === "box") {
            const {start,point} = this.drag;
            ctx.fillStyle = "rgba(196,91,44,.10)";
            ctx.strokeStyle = "#c45b2c";
            ctx.lineWidth = 1.2/this.scale;
            ctx.fillRect(...start,...sub(point,start));
            ctx.strokeRect(...start,...sub(point,start));
        }
        $("zoom").value = Math.round(s.zoom*100)+"%";
        $("selection").textContent = s.part.name + "   ·   " + t.nodes + " " + s.nodes.size + " / " + item.nodes.length;
        this.setSpace(this.space);
    }

    setSpace(pressed) {
        this.space = pressed;
        this.canvas.style.cursor = pressed || this.s.tool === "pan" ? "grab" : this.s.tool === "move" ? "default" : "crosshair";
    }

    zoom(factor, point = this.center) {
        const s = this.s, next = clamp(s.zoom*factor,.12,18);
        const anchor = sub(point,this.center);
        s.pan = add(anchor,mul(sub(s.pan,anchor),next/s.zoom));
        s.zoom = next;
        this.draw();
    }

    focusSprings() {
        const s = this.s;
        const mobile = new Set(s.project.bones.filter(b => b.physics && !b.physics.anchored).map(b => b.id));
        const parts = s.project.parts.filter(p => p.boneWeights.some(row => row.some(w => mobile.has(w.bone))));
        if (!parts.length || !this.canvas.clientWidth) return;
        const b = bounds(parts.flatMap(p => {
            const {left,top,right,bottom} = this.scene.get(p.id).box;
            return [[left,top],[right,bottom]];
        }));
        const available = .55*Math.min(this.canvas.clientWidth,this.canvas.clientHeight)/Math.max(1,b.width,b.height);
        s.zoom = clamp(available*s.zoom/this.scale,.25,6);
        s.pan = [0,0];
        this.draw();
        s.pan = mul(sub(s.project.asset.center,[b.left+b.width/2,b.top+b.height/2]),this.scale);
    }

    world(screen) {
        return add(this.s.project.asset.center,mul(sub(sub(screen,this.center),this.s.pan),1/this.scale));
    }

    startBone(common) {
        const s = this.s, rig = s.view().bones;
        const hits = [];
        for (const bone of s.project.bones) {
            const world = rig.get(bone.id).world;
            for (const tip of [false,true]) {
                const point = transform(world,[tip ? bone.length : 0,0]);
                const d = distance(point,common.start)*this.scale;
                if (d < common.hitRadius) hits.push({bone,tip,d:d+(bone.id === s.boneId ? 0 : 1)});
            }
        }
        if (!hits.length) return false;
        hits.sort((a,b) => a.d-b.d);
        const {bone,tip} = hits[0];
        s.boneId = bone.id;
        s.refresh(false);
        if (s.activeClip && !s.autoKey && !atTime(s.trackKeys("bones"),s.time)) {
            report(new EditorError("needKey"));
            return true;
        }
        const parent = bone.parent ? inverse(rig.get(bone.parent).world) : [1,0,0,1,0,0];
        const value = sample(s.activeClip ? s.trackKeys("bones") : [],s.time) ?? neutral();
        this.drag = {...common,type:"bone",before:s.snapshot(),tip,parent,value,position:bone.position,
            rotation:bone.rotation,origin:add(bone.position,value.translation),changed:false};
        return true;
    }

    moveBone(d) {
        const s = this.s;
        const at = transform(d.parent,d.point);
        const delta = sub(at,transform(d.parent,d.start));
        if (!d.tip) {
            if (s.activeClip) putFrame(s,"bones",{translation:add(d.value.translation,delta)});
            else s.bone.position = add(d.position,delta);
        } else {
            const axis = sub(at,d.origin);
            const angle = Math.atan2(axis[1],axis[0])/radians;
            if (s.activeClip) putFrame(s,"bones",{rotation:angle-d.rotation});
            else {
                s.bone.rotation = angle;
                s.bone.length = clamp(Math.hypot(...axis),1,2000);
            }
        }
        d.changed = true;
    }

    press(e) {
        if (!this.s.project || e.button > 1) return;
        this.canvas.focus();
        this.canvas.setPointerCapture(e.pointerId);
        if (e.pointerType !== "touch") return this.start(e);
        this.touches.set(e.pointerId,local(e,this.canvas));
        if (this.touches.size === 1) {
            // Wait for a move or release so a second finger can start a gesture without editing.
            this.touchStart = e;
        } else if (this.touches.size === 2) {
            this.touchStart = null;
            this.cancelDrag();
            this.pinch = {...this.fingers(),zoom:this.s.zoom,pan:this.s.pan};
        }
    }

    fingers() {
        const [a,b] = this.touches.values();
        return {center:mul(add(a,b),.5),span:Math.max(1,distance(a,b))};
    }

    start(e) {
        if (this.drag) return;
        const s = this.s, screen = local(e,this.canvas), start = this.world(screen);
        const hitRadius = e.pointerType === "touch" ? 20 : 8;
        const common = {pointer:e.pointerId,start,point:start,screen,hitRadius};
        if (e.button === 1 || this.space || s.tool === "pan") {
            this.drag = {...common,type:"pan",pan:s.pan};
            return;
        }
        s.playing = "";
        if (s.tab === "rig" && s.tool === "move" && this.startBone(common)) return;
        const multi = e.shiftKey || e.metaKey || e.ctrlKey;
        const hit = this.positions.map((p,i) => ({i,d:distance(p,start)*this.scale}))
            .filter(h => s.mesh && h.d < hitRadius).sort((a,b) => a.d-b.d)[0];
        if (s.tool === "box") {
            this.drag = {...common,type:"box",original:multi ? new Set(s.nodes) : new Set()};
            s.nodes = new Set(this.drag.original);
            this.draw();
            return;
        }
        if (s.tool === "addPoint" && s.editable) {
            s.edit(() => { s.nodes = new Set([insertNode(s.project,s.part,this.positions,start)]); });
            return;
        }
        if (s.tool === "connect" && s.editable) {
            if (!hit) return;
            const previous = [...s.nodes][0];
            if (s.nodes.size === 1 && previous !== hit.i) s.edit(() => connect(s.part,previous,hit.i));
            s.nodes = new Set([hit.i]);
            s.refresh();
            return;
        }
        if (hit) {
            if (multi && s.nodes.has(hit.i)) { s.nodes.delete(hit.i); this.draw(); return; }
            if (!multi && !s.nodes.has(hit.i)) s.nodes.clear();
            s.nodes.add(hit.i);
        } else {
            const picked = this.scene.pick(...start,p => !locked(s.project,p));
            if (multi || !picked && !s.nodes.size) {
                this.drag = {...common,type:"box",original:multi ? new Set(s.nodes) : new Set()};
                s.nodes = new Set(this.drag.original);
                this.draw();
                return;
            }
            if (picked && !s.nodes.size && picked.id !== s.partId && picked.parent !== s.partId) s.select(picked.id);
            else if (s.tool === "move" && !picked) { s.nodes.clear(); s.refresh(); return; }
        }
        s.refresh(false);
        if (!s.editable) return;
        if (s.mode === "animation" && (!s.clip || !s.autoKey && !atTime(s.trackKeys("deforms"),s.time))) {
            report(new EditorError("needKey")); return;
        }
        const weights = influence(s.part,this.positions,s.nodes,s.soft ? s.radius : 0);
        this.drag = {...common,type:"nodes",before:s.snapshot(),positions:this.positions,weights,
            project:s.project,changed:false};
    }

    queueMove(e) {
        if (this.touches.has(e.pointerId)) this.touches.set(e.pointerId,local(e,this.canvas));
        if (!this.pinch && !this.touchStart && this.drag?.pointer !== e.pointerId) return;
        this.pending = e;
        if (!this.moveFrame) this.moveFrame = requestAnimationFrame(() => {
            this.moveFrame = 0;
            try { this.flushMove(); }
            catch (error) { this.cancelDrag(); report(error); }
        });
    }

    flushMove() {
        const e = this.pending;
        this.pending = null;
        if (this.pinch) {
            if (this.touches.size < 2) return;
            const initial = this.pinch, now = this.fingers();
            const zoom = clamp(initial.zoom*now.span/initial.span,.12,18);
            const anchor = sub(sub(initial.center,this.center),initial.pan);
            this.s.pan = sub(sub(now.center,this.center),mul(anchor,zoom/initial.zoom));
            this.s.zoom = zoom;
            this.draw();
            return;
        }
        if (this.touchStart) {
            const first = this.touchStart;
            this.touchStart = null;
            this.start(first);
        }
        const d = this.drag, s = this.s;
        if (!d || d.pointer !== e?.pointerId) return;
        const screen = local(e,this.canvas);
        if (d.last && distance(screen,d.last) < .001) return;
        d.last = screen;
        d.point = this.world(screen);
        if (d.type === "pan") s.pan = add(d.pan,sub(screen,d.screen));
        if (d.type === "box") {
            const b = bounds([d.start,d.point]);
            s.nodes = new Set(d.original);
            this.positions.forEach(([x,y],i) => {
                if (x >= b.left && x <= b.right && y >= b.top && y <= b.bottom) s.nodes.add(i);
            });
        }
        if (d.type === "bone" && distance(screen,d.screen) >= 1) this.moveBone(d);
        if (d.type === "nodes") {
            if (!d.changed && distance(screen,d.screen)<.125) return;
            d.changed = true;
            s.project = dragProject(d.project,s.partId,s.mode,s.clipId);
            const deltas = deformation(s.part,d.positions,d.weights,d.start,d.point,s.tool);
            moveNodes(s.project,s.part,s.view(),s.mode,deltas);
        }
        this.draw();
    }

    cancelDrag() {
        cancelAnimationFrame(this.moveFrame);
        this.moveFrame = 0;
        this.pending = null;
        const d = this.drag;
        this.drag = null;
        if (d?.changed) this.s.restore(d.before);
        else if (d) this.s.refresh(false);
    }

    end(e,cancel) {
        const touch = this.touches.has(e.pointerId);
        if (!touch && this.drag?.pointer !== e.pointerId) return;
        cancelAnimationFrame(this.moveFrame);
        this.moveFrame = 0;
        try {
            if (cancel) return this.cancelDrag();
            // A pointer can be released between animation frames. Commit its final coordinates.
            if (touch) this.touches.set(e.pointerId,local(e,this.canvas));
            this.pending = e;
            this.flushMove();
        } catch (error) {
            this.cancelDrag();
            report(error);
            return;
        } finally {
            this.touches.delete(e.pointerId);
            this.touchStart = null;
            if (!this.touches.size) this.pinch = null;
        }
        const d = this.drag;
        this.drag = null;
        if (!d) return;
        const s = this.s;
        if (d.changed) {
            try { s.commit(d.before); }
            catch (err) { s.restore(d.before); report(err); }
        } else s.refresh(false);
    }
}
