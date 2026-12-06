import {t} from "./language.mjs";
import {$, button, dialog, el, field, input, report, row, select, tip} from "./ui.mjs";
import {EditorError} from "./errors.mjs";
import {clamp, zero} from "./geometry.mjs";
import {blankClip, clone, defaultPhysics, GROUP, newId} from "./project.mjs";
import {frame, pose} from "./pose.mjs";
import {atTime, autoWeights, curve, evaluateBones, inverse, neutral, normalized, putKey, sample, trackKeys, transform} from "./motion.mjs";

function pair(a,b) {
    const node = el("div","two");
    node.append(a,b);
    return node;
}

function createBone(s) {
    const parent = s.bone;
    const bone = {
        id:newId(), name:t.bone+" "+(s.project.bones.length+1), parent:parent?.id ?? "",
        position:parent ? [parent.length,0] : [...s.project.asset.center], rotation:0, length:32, physics:defaultPhysics()
    };
    s.project.bones.push(bone);
    s.boneId = bone.id;
}

function parentOptions(s) {
    const excluded = new Set([s.boneId]);
    for (let count = 0; count < s.project.bones.length; count++) {
        for (const b of s.project.bones) if (excluded.has(b.parent)) excluded.add(b.id);
    }
    return [["",t.root],...s.project.bones.filter(b => !excluded.has(b.id)).map(b => [b.id,b.name])];
}

function reparent(s,bone,parent) {
    const rig = evaluateBones(s.project);
    const old = rig.get(bone.id).rest;
    const next = parent ? rig.get(parent).rest : [1,0,0,1,0,0];
    bone.position = transform(inverse(next),[old[4],old[5]]);
    bone.rotation = (Math.atan2(old[1],old[0])-Math.atan2(next[1],next[0]))*180/Math.PI;
    bone.parent = parent;
}

function deleteBone(s) {
    const id = s.boneId;
    for (const b of s.project.bones) if (b.parent === id) reparent(s,b,s.bone.parent);
    s.project.bones = s.project.bones.filter(b => b.id !== id);
    for (const p of s.project.parts)
        p.boneWeights = p.boneWeights.map(row => normalized(row.filter(w => w.bone !== id)));
    for (const c of s.project.animations) c.bones = c.bones.filter(track => track.bone !== id);
    s.boneId = s.project.bones[0]?.id;
    s.springs.reset();
}

function rigging(s) {
    const box = el("section","stack");
    const bones = select(s.project.bones.map(b => [b.id,b.name]),s.boneId,id => {
        s.boneId = id;
        s.refresh(false);
    });
    const add = button(t.addBone,() => s.edit(() => createBone(s)),"plus");
    const remove = button(t.delete,() => s.edit(() => deleteBone(s)),"trash");
    remove.disabled = !s.bone;
    box.append(el("h2","",t.skeleton),row(add,remove));
    if (!s.bone) return box;
    const b = s.bone;
    const change = (key,v) => s.edit(() => {b[key] = v; s.springs.reset();});
    const position = i => input(+b.position[i].toFixed(4),v => s.edit(() => {b.position[i] = v;}),-100000,100000);
    box.append(bones,field(t.name,input(b.name,v => change("name",v))),
        field(t.parent,select(parentOptions(s),b.parent,id => s.edit(() => reparent(s,b,id)))),
        pair(field("X",position(0)),field("Y",position(1))),
        pair(field(t.rotation,input(+b.rotation.toFixed(3),v => change("rotation",v),-36000,36000)),
            field(t.length,input(+b.length.toFixed(3),v => change("length",v),1,2000))));
    const physics = b.physics ?? defaultPhysics();
    const set = (key,v) => s.edit(() => {
        b.physics = {...physics,[key]:v};
        s.sway = s.animated;
        s.springs.reset();
    });
    const param = (key,min,max) => field(t[key],input(physics[key],v => set(key,v),min,max));
    box.append(field(t.spring,input(!physics.anchored,v => set("anchored",!v))));
    if (!physics.anchored) box.append(pair(param("stiffness",0,5000),param("damping",0,500)),
        pair(param("maxAngle",0,180),param("drive",-10,10)));
    box.append(row(button(t.resetSway,() => {s.springs.reset(); s.refresh(false);},"reset"),
        button(t.demo,() => document.querySelector('[data-act="demo"]').click(),"wave")));
    return box;
}

function binding(s) {
    const box = el("section","stack");
    const bind = (label,fn) => {
        const b = button(label,() => s.edit(() => s.layerTargets().forEach(fn)));
        b.disabled = !s.layerTargets().length;
        return b;
    };
    box.append(el("h2","",t.weights),el("span","",s.part.name),
        row(bind(t.rigid,p => {p.boneWeights = p.nodes.map(() => [{bone:s.boneId,weight:1}]);}),
            bind(t.autoWeights,p => autoWeights(s.project,p,pose(p,frame(s.project,[0,0])).nodes))),
        bind(t.unbind,p => {p.boneWeights = [];}));
    if (s.nodes.size && s.editable && s.part.role !== GROUP) {
        const first = [...s.nodes][0];
        const value = s.part.boneWeights[first]?.find(w => w.bone === s.boneId)?.weight ?? 0;
        box.append(field(t.weight,input(+value.toFixed(4),weight => s.edit(() => {
            const p = s.part;
            if (!p.boneWeights.length) p.boneWeights = p.nodes.map(() => []);
            for (const i of s.nodes) {
                const others = normalized(p.boneWeights[i].filter(w => w.bone !== s.boneId));
                for (const w of others) w.weight *= 1-weight;
                p.boneWeights[i] = normalized([...others,{bone:s.boneId,weight}]);
            }
        }),0,1)));
    }
    return box;
}

export function putFrame(s,type,changes = {}) {
    if (!s.clip || type === "bones" && !s.bone) return;
    const keys = s.trackKeys(type,true);
    const old = atTime(keys,s.time);
    const values = sample(keys,s.time);
    const easing = old?.curve ?? curve();
    let data;
    if (type === "views") data = {angle:[...s.angle],curve:easing};
    if (type === "bones") {
        const v = values ?? neutral();
        data = {translation:[...v.translation],rotation:v.rotation,scale:[...v.scale],curve:easing};
    }
    if (type === "layers") data = s.view().states.get(s.partId);
    if (type === "deforms") data = {offsets:clone(values?.offsets ?? s.part.nodes.map(zero)),curve:easing};
    putKey(keys,s.time,{...data,...changes});
    s.track = type;
}

function animationPose(s) {
    const box = el("section","stack");
    const keys = s.trackKeys("bones"), value = sample(keys,s.time) ?? neutral();
    function record(changes) {
        if (!s.autoKey && !atTime(keys,s.time)) { report(new EditorError("needKey")); showRig(s); return; }
        s.edit(() => putFrame(s,"bones",changes));
    }
    const axis = (key,i,min,max) => input(+value[key][i].toFixed(4),v => {
        const next = [...value[key]];
        next[i] = v;
        record({[key]:next});
    },min,max);
    box.append(el("h2","",t.boneKey),
        field(t.rotation,input(+value.rotation.toFixed(3),v => record({rotation:v}),-36000,36000)),
        pair(field(t.offset+" X",axis("translation",0,-100000,100000)),field(t.offset+" Y",axis("translation",1,-100000,100000))),
        pair(field(t.size+" X",axis("scale",0,.05,20)),field(t.size+" Y",axis("scale",1,.05,20))));
    return box;
}

export function showRig(s) {
    if (s.tab !== "rig") return;
    const children = [rigging(s)];
    if (s.bone && s.activeClip) children.push(animationPose(s));
    if (s.bone) children.push(binding(s));
    $("rig").replaceChildren(...children);
}

function clipSettings(s) {
    const id = s.clipId;
    const current = () => s.project.animations.find(clip => clip.id === id);
    const c = current();
    const change = (key,value) => s.edit(() => {
        const clip = current();
        if (key === "duration") {
            const ratio = value/clip.duration;
            const tracks = [clip.views,...[...clip.bones,...clip.layers,...clip.deforms].map(track => track.keys)];
            for (const keys of tracks) for (const k of keys) k.time = Math.min(value,k.time*ratio);
            s.time = Math.min(value,s.time*ratio);
        }
        clip[key] = value;
    });
    const remove = button(t.deleteClip,() => {
        $("dialog").close();
        s.edit(() => {
            s.project.animations = s.project.animations.filter(clip => clip.id !== id);
            s.clipId = s.project.animations[0]?.id;
            s.seek(0);
        });
    },"trash");
    remove.className = "danger";
    dialog(t.clipSettings,field(t.name,input(c.name,v => change("name",v))),
        pair(field(t.duration,input(c.duration,v => change("duration",v),.1,120)),
            field(t.fps,input(c.fps,v => change("fps",v),1,120,1))),
        field(t.loop,input(c.loop,v => change("loop",v))),remove,button(t.done,() => $("dialog").close()));
}

function moveKey(s,keys,from,time) {
    s.edit(() => {
        const key = atTime(keys,from), occupied = atTime(keys,time);
        if (!key || occupied && occupied !== key) throw new EditorError("occupied");
        key.time = time;
        keys.sort((a,b) => a.time-b.time);
        s.springs.jump();
        s.seek(time);
    });
}

function keySettings(s,type,time) {
    // Undo and validation rollback replace the document. Resolve the live key on each edit.
    const clipId = s.clipId, target = type === "bones" ? s.boneId : s.partId;
    const keys = () => trackKeys(s.project.animations.find(c => c.id === clipId),type,target);
    const current = () => atTime(keys(),time);
    const k = current();
    const fields = [field(t.time,input(time,next => {
        moveKey(s,keys(),time,next);
        time = next;
    },0,s.clip.duration))];
    if (k.curve) {
        fields.push(field(t.interpolation,select([[0,t.linear],[1,t.hold],[2,t.bezier]],k.curve.type,v => {
            s.edit(() => {current().curve.type = +v;});
            keySettings(s,type,time);
        })));
        if (k.curve.type === 2) {
            const set = (name,i,v) => s.edit(() => {current().curve[name][i] = v;});
            const x1 = input(k.curve.c1[0],v => {set("c1",0,v); x2.min = v;},0,k.curve.c2[0]);
            const x2 = input(k.curve.c2[0],v => {set("c2",0,v); x1.max = v;},k.curve.c1[0],1);
            for (const [name,x] of [["c1",x1],["c2",x2]]) {
                fields.push(pair(field(name+" X",x),field(name+" Y",input(k.curve[name][1],v => set(name,1,v),-2,3))));
            }
        }
    } else {
        fields.push(field(t.visible,input(k.visible,v => s.edit(() => {current().visible = v;}))),
            field(t.order,input(k.order,v => s.edit(() => {current().order = v;}),-10000,10000,1)));
    }
    fields.push(button(t.deleteKey,() => {
        $("dialog").close();
        s.edit(() => {
            const track = keys();
            const index = track.indexOf(current());
            if (index >= 0) track.splice(index,1);
            s.seek(s.time);
        });
    },"trash"),button(t.done,() => $("dialog").close()));
    dialog(t.key, ...fields);
}

function draggableKey(node,rail,s,type,time) {
    let start = null, moved = false;
    const targetTime = x => {
        const rect = rail.getBoundingClientRect();
        const seconds = (x-rect.left)/rect.width*s.clip.duration;
        return clamp(Math.round(seconds*s.clip.fps)/s.clip.fps,0,s.clip.duration);
    };
    node.onpointerdown = e => {
        if (e.button !== 0) return;
        s.playing = "";
        start = e.clientX;
        moved = false;
        node.setPointerCapture(e.pointerId);
    };
    node.onpointermove = e => {
        if (start === null || !node.hasPointerCapture(e.pointerId)) return;
        if (!moved && Math.abs(e.clientX-start)<3) return;
        moved = true;
        const next = targetTime(e.clientX);
        node.style.left = 100*next/s.clip.duration+"%";
        node.title = next.toFixed(3)+" "+t.seconds;
    };
    node.onpointercancel = node.onlostpointercapture = () => {
        if (start === null) return;
        start = null;
        node.style.left = 100*time/s.clip.duration+"%";
        node.title = node.getAttribute("aria-label");
    };
    node.onpointerup = e => {
        if (start === null) return;
        moved ||= Math.abs(e.clientX-start)>=3;
        start = null;
        if (!moved) return;
        try { moveKey(s,s.trackKeys(type),time,targetTime(e.clientX)); }
        catch (error) { report(error); }
    };
    node.addEventListener("click",e => {
        if (moved && e.detail) e.stopImmediatePropagation();
    },true);
}

export function updateTime(s) {
    if (!s.activeClip || !$("scrub")) return;
    $("scrub").value = s.time;
    $("clock").value = s.time.toFixed(2)+" / "+s.clip.duration.toFixed(2)+" "+t.seconds;
    $("timeline").style.setProperty("--time",100*s.time/s.clip.duration+"%");
}

export function showTimeline(s,redraw) {
    const box = $("timeline");
    box.hidden = s.mode !== "animation";
    if (box.hidden) return;
    const addClip = button(t.addClip,() => s.edit(() => {
        const clip = blankClip(t.clip+" "+(s.project.animations.length+1));
        s.project.animations.push(clip);
        s.clipId = clip.id;
        s.time = 0;
    }),"plus",!!s.clip);
    box.replaceChildren(addClip);
    if (!s.clip) return;
    const choose = select(s.project.animations.map(c => [c.id,c.name]),s.clipId,id => {
        s.playing = "";
        s.clipId = id;
        s.springs.jump();
        s.seek(0);
        s.refresh();
    });
    const play = button(s.playing === "clip" ? t.pause : t.play,() => {
        if (s.time >= s.clip.duration) s.seek(0);
        s.playing = s.playing === "clip" ? "" : "clip";
        s.springs.jump();
        s.refresh(false);
    },s.playing === "clip" ? "pause" : "play",true);
    const autoplay = field(t.autoKey,input(s.autoKey,v => {s.autoKey = v;}));
    const seek = time => {
        s.playing = "";
        s.springs.jump();
        s.seek(clamp(time,0,s.clip.duration));
        updateTime(s);
        showRig(s);
        redraw();
    };
    const slider = el("input");
    Object.assign(slider,{id:"scrub",type:"range",min:0,max:s.clip.duration,step:"any"});
    tip(slider,t.time);
    slider.oninput = () => seek(Math.round(+slider.value*s.clip.fps)/s.clip.fps);
    slider.onchange = () => s.refresh();
    const clock = el("output");
    clock.id = "clock";
    box.replaceChildren(row(choose,addClip,button(t.clipSettings,() => clipSettings(s),"sliders",true),autoplay),
        row(play,slider,clock));
    for (const type of ["views","bones","layers","deforms"]) {
        const rail = el("div","rail");
        for (const k of s.trackKeys(type)) {
            const key = button(t.key+" "+k.time.toFixed(3),() => {
                s.track = type;
                seek(k.time);
                s.refresh();
                keySettings(s,type,k.time);
            },"",true);
            key.style.left = 100*k.time/s.clip.duration+"%";
            draggableKey(key,rail,s,type,k.time);
            rail.append(key);
        }
        rail.onclick = e => {
            if (e.target !== rail) return;
            const fraction = (e.clientX-rail.getBoundingClientRect().left)/rail.clientWidth;
            seek(Math.round(fraction*s.clip.duration*s.clip.fps)/s.clip.fps);
            s.refresh();
        };
        const add = button(t.key+" · "+t[type],() => s.edit(() => putFrame(s,type)),"plus",true);
        add.disabled = type === "bones" && !s.bone || type === "deforms" && !s.editable;
        const track = el("div","track");
        track.append(el("span","",t[type]),rail,add);
        box.append(track);
    }
    updateTime(s);
}
