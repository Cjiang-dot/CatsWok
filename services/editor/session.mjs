import {GROUP, MASK, locked, partById, serialize} from "./project.mjs";
import {frame, layerState} from "./pose.mjs";
import {Springs, sample, trackKeys} from "./motion.mjs";

export class Session {
    project = null;
    models = [];
    selected = new Set();
    nodes = new Set();
    past = [];
    future = [];
    springs = new Springs();
    angle = [0,0];
    mode = "base";
    tool = "move";
    tab = "monitor";
    time = 0;
    playing = "";
    mesh = true;
    showCat = true;
    soft = false;
    radius = 36;
    zoom = 1;
    pan = [0,0];
    clipboard = null;
    autoKey = true;
    track = "views";
    refresh = () => {};

    get part() { return partById(this.project,this.partId); }
    get bone() { return this.project.bones.find(b => b.id === this.boneId); }
    get clip() { return this.project.animations.find(c => c.id === this.clipId); }
    get activeClip() { return this.mode === "animation" ? this.clip : null; }
    get dirty() { return this.current !== this.saved; }
    get animated() { return this.project.bones.some(b => b.physics && !b.physics.anchored); }
    get options() { return {showCat:this.showCat,model:this.models[this.project.skin]}; }
    get editable() { return this.part && !locked(this.project,this.part); }

    load(project, title, handle = null) {
        const text = serialize(project);
        this.project = project;
        this.current = this.saved = text;
        this.title = title;
        this.handle = handle;
        this.past = [];
        this.future = [];
        this.angle = [0,0];
        this.playing = "";
        this.mode = "base";
        this.tool = "move";
        this.tab = "monitor";
        this.showCat = true;
        this.collapsed = new Set(project.parts.filter(p => p.collapsed).map(p => p.id));
        this.sway = this.animated;
        this.clipboard = null;
        this.springs.reset();
        this.clipId = project.animations[0]?.id;
        this.boneId = project.bones[0]?.id;
        this.time = 0;
        this.fit();
        const visible = project.parts.filter((p,i) => p.role !== GROUP && p.role !== MASK &&
            !locked(project,p) && layerState(p,i,this.angle).visible && p.style.hasFill);
        const spring = project.bones.find(b => b.physics && !b.physics.anchored);
        const moving = spring && visible.find(p => p.boneWeights.some(ws => ws.some(w => w.bone === spring.id)));
        const initial = moving ?? visible[0] ?? project.parts[0];
        this.collapsed.delete(initial.parent);
        this.select(initial.id);
    }

    fit() {
        this.zoom = 1;
        this.pan = [0,0];
    }

    select(id, multi = false) {
        if (!multi) this.selected.clear();
        if (multi && this.selected.has(id) && this.selected.size > 1) this.selected.delete(id);
        else this.selected.add(id);
        this.partId = this.selected.has(id) ? id : [...this.selected][this.selected.size-1];
        this.nodes.clear();
    }

    view(angle = this.angle, live = true) {
        return frame(this.project,angle,this.activeClip,this.time,live && this.sway ? this.springs.states : undefined);
    }

    seek(time) {
        this.time = time;
        const key = sample(this.activeClip?.views ?? [],time);
        if (key) this.angle = [...key.angle];
    }

    layerTargets() {
        return this.project.parts.filter(p => (this.selected.has(p.id) || this.selected.has(p.parent)) &&
            p.role !== GROUP && !locked(this.project,p));
    }

    trackKeys(type = this.track, create = false) {
        return trackKeys(this.clip,type,type === "bones" ? this.boneId : this.partId,create);
    }

    snapshot() {
        return {text:this.current,part:this.partId,bone:this.boneId,clip:this.clipId};
    }

    restore(entry) {
        this.project = JSON.parse(entry.text);
        this.current = entry.text;
        this.select(entry.part);
        this.boneId = entry.bone;
        this.clipId = entry.clip;
        this.playing = "";
        this.springs.reset();
        if (this.clip) this.seek(Math.min(this.time,this.clip.duration));
        this.refresh();
    }

    history(redo) {
        const [from,to] = redo ? [this.future,this.past] : [this.past,this.future];
        if (!from.length) return;
        to.push(this.snapshot());
        this.restore(from.pop());
    }

    commit(before) {
        const next = serialize(this.project);
        if (next !== before.text) {
            this.past.push(before);
            this.future = [];
            this.current = next;
            let size = 0;
            for (let i = this.past.length-1; i >= 0; --i) {
                size += this.past[i].text.length;
                if (size > 32*1024*1024 || this.past.length-i > 50) {
                    this.past.splice(0,i+1);
                    break;
                }
            }
        }
        this.refresh();
    }

    edit(change) {
        const before = this.snapshot();
        this.playing = "";
        try {
            change();
            this.commit(before);
        } catch (e) {
            this.restore(before);
            throw e;
        }
    }
}
