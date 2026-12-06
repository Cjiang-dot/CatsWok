import {t} from "./messages.mjs";
import {$, el, status} from "./ui.mjs";
import {add, sub, mul, distance, clamp, bounds, same} from "./geometry.mjs";
import {locked} from "./project.mjs";
import {connect, insertNode, moveNodes, influence, deformation} from "./mesh.mjs";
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
    ctx.strokeStyle = "#087da399";
    ctx.stroke();
    ctx.strokeStyle = "#00678f";
    ctx.lineWidth = 1.4/scale;
    for (const [a,b] of s.part.constraints) {
        ctx.beginPath(); ctx.moveTo(...nodes[a]); ctx.lineTo(...nodes[b]); ctx.stroke();
    }
    for (const [i,p] of nodes.entries()) {
        const selected = s.nodes.has(i);
        dot(ctx,p,(selected ? 4.4 : 2.8)/scale,selected ? "#ffc450" : "#ebfcff","#006289");
    }
}
function skeleton(ctx, s, view, scale) {
    ctx.lineWidth = 2/scale;
    for (const bone of s.project.bones) {
        const matrix = view.bones.get(bone.id).world;
        const a = transform(matrix,[0,0]), b = transform(matrix,[bone.length,0]);
        const active = bone.id === s.boneId;
        const color = active ? "#ffb73b" : "#db4fbb";
        ctx.strokeStyle = "#422345";
        ctx.beginPath();
        ctx.moveTo(...a); ctx.lineTo(...b); ctx.stroke();
        ctx.strokeStyle = color;
        ctx.lineWidth = 3/scale;
        ctx.stroke();
        dot(ctx,a,5/scale,color,"#422345");
        dot(ctx,b,3/scale,color,"#422345");
    }
}

export class Stage {
    canvas = $("canvas");
    drag = null;
    space = false;

    constructor(session, changeAngle) {
        this.s = session;
        this.changeAngle = changeAngle;
        this.canvas.onpointerdown = e => this.start(e);
        this.canvas.onpointermove = e => this.move(e);
        this.canvas.onpointerup = e => this.end(e,false);
        this.canvas.onpointercancel = e => this.end(e,true);
        this.canvas.onlostpointercapture = e => this.end(e,true);
        this.canvas.onwheel = e => {
            e.preventDefault();
            this.zoom(Math.exp(-e.deltaY*.0015),local(e,this.canvas));
        };
        for (const [i,name] of views.entries()) {
            const button = el("button");
            button.dataset.view = i;
            button.append(el("canvas"),el("span","",name));
            button.onclick = () => changeAngle([...session.project.monitors[i]]);
            $("views").append(button);
        }
        const pad = $("pad");
        const update = e => {
            const [x,y] = local(e,pad);
            const axis = (value,size) => clamp(2*(value-12)/(size-24)-1,-1,1);
            changeAngle([axis(x,pad.clientWidth),axis(y,pad.clientHeight)]);
        };
        pad.onpointerdown = e => { pad.setPointerCapture(e.pointerId); update(e); };
        pad.onpointermove = e => { if (pad.hasPointerCapture(e.pointerId)) update(e); };
        const observer = new ResizeObserver(() => requestAnimationFrame(() => {
            if (!session.project) return;
            this.draw();
            this.thumbnails();
        }));
        for (const node of [$("stage"),$("views"),pad]) observer.observe(node);
    }

    thumbnails() {
        const s = this.s;
        if (!$("views").clientWidth) return;
        for (const [i,button] of [...$("views").children].entries()) {
            const {ctx,w,h} = context(button.firstChild);
            fit(ctx,s.project.asset,w,h,3);
            draw(ctx,s.project,s.view(s.project.monitors[i],false),s.options);
        }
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
        ctx.strokeStyle = "#475260";
        ctx.strokeRect(12,12,w-24,h-24);
        ctx.beginPath();
        ctx.moveTo(w/2,12); ctx.lineTo(w/2,h-12);
        ctx.moveTo(12,h/2); ctx.lineTo(w-12,h/2); ctx.stroke();
        for (const p of s.project.monitors) dot(ctx,screen(p),2.6,"#82929e","#253039");
        for (const k of s.part.angleKeys) if (k.offsets.length) dot(ctx,screen(k.angle),3,"#da83ce","#462940");
        const p = screen(s.angle);
        ctx.strokeStyle = "#84dfc599";
        ctx.setLineDash([3,4]); ctx.beginPath();
        ctx.moveTo(12,p[1]); ctx.lineTo(w-12,p[1]); ctx.moveTo(p[0],12); ctx.lineTo(p[0],h-12);
        ctx.stroke(); ctx.setLineDash([]);
        dot(ctx,p,8,"#87e1c433","#87e1c455");
        dot(ctx,p,4.8,"#87e1c4","#0f3027");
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
            ctx.fillStyle = "#189eae22";
            ctx.strokeStyle = "#006893";
            ctx.lineWidth = 1/this.scale;
            ctx.fillRect(...start,...sub(point,start));
            ctx.strokeRect(...start,...sub(point,start));
        }
        $("zoom").value = Math.round(s.zoom*100)+"%";
        $("selection").textContent = s.part.name + "   ·   " + t.nodes + " " + s.nodes.size + " / " + item.nodes.length;
        this.canvas.style.cursor = this.space || s.tool === "pan" ? "grab" : s.tool === "move" ? "default" : "crosshair";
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
        const b = bounds(parts.flatMap(p => this.scene.get(p.id).nodes));
        const available = Math.min(this.canvas.clientWidth/(b.width+95),this.canvas.clientHeight/(b.height+120));
        s.zoom = clamp(available*s.zoom/this.scale,1,6);
        s.pan = [0,0];
        this.draw();
        s.pan = mul(sub(s.project.asset.center,[b.left+b.width/2,b.top+b.height/2+24]),this.scale);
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
                if (d < 9) hits.push({bone,tip,d:d+(bone.id === s.boneId ? 0 : 1)});
            }
        }
        if (!hits.length) return false;
        hits.sort((a,b) => a.d-b.d);
        const {bone,tip} = hits[0];
        s.boneId = bone.id;
        s.refresh(false);
        if (s.activeClip && !s.autoKey && !atTime(s.trackKeys("bones"),s.time)) {
            status(t.needKey,true);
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

    start(e) {
        if (this.drag || e.button > 1) return;
        const s = this.s, screen = local(e,this.canvas), start = this.world(screen);
        this.canvas.focus();
        this.canvas.setPointerCapture(e.pointerId);
        const common = {pointer:e.pointerId,start,point:start,screen};
        if (e.button === 1 || this.space || s.tool === "pan") {
            this.drag = {...common,type:"pan",pan:s.pan};
            return;
        }
        s.playing = "";
        if (s.tab === "rig" && s.tool === "move" && this.startBone(common)) return;
        const multi = e.shiftKey || e.metaKey || e.ctrlKey;
        const hit = this.positions.map((p,i) => ({i,d:distance(p,start)*this.scale}))
            .filter(h => s.mesh && h.d < 8).sort((a,b) => a.d-b.d)[0];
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
            status(t.needKey,true); return;
        }
        const weights = influence(this.positions,s.nodes,s.soft ? s.radius : 0);
        this.drag = {...common,type:"nodes",before:s.snapshot(),positions:this.positions,weights,
            project:s.project,changed:false};
    }

    move(e) {
        const d = this.drag, s = this.s;
        if (!d || d.pointer !== e.pointerId) return;
        const screen = local(e,this.canvas);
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
            if (!d.changed && distance(screen,d.screen)<1) return;
            d.changed = true;
            // Only the selected cage, its children and active animation can change during a drag.
            const parts = d.project.parts.map(p => p.id === s.partId || p.parent === s.partId ? structuredClone(p) : p);
            s.project = {...d.project,parts};
            if (s.activeClip) s.project.animations = structuredClone(d.project.animations);
            const deltas = deformation(d.positions,d.weights,d.start,d.point,s.tool,s.part.mirror);
            moveNodes(s.project,s.part,s.view(),s.mode,deltas);
        }
        this.draw();
    }

    end(e,cancel) {
        const d = this.drag;
        if (!d || d.pointer !== e.pointerId) return;
        this.drag = null;
        const s = this.s;
        if (d.changed) {
            if (cancel) s.restore(d.before);
            else {
                try { s.commit(d.before); }
                catch (err) { s.restore(d.before); throw err; }
            }
        } else s.refresh(false);
    }
}
