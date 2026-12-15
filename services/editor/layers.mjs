import {t} from "./language.mjs";
import {$, button, dialog, el, field, icon, input, report, row, select, status} from "./ui.mjs";
import {EditorError} from "./errors.mjs";
import {GROUP, MASK, clone, locked, newId, partById} from "./project.mjs";
import {add, clamp, grid, gridIndex, same, sub, zero} from "./geometry.mjs";
import {angleKey, layerState, pose, frame} from "./pose.mjs";
import {atTime, putKey, trackKeys} from "./motion.mjs";
import {hex} from "./render.mjs";
import {views} from "./files.mjs";
import {copyPose, fitGroup, groupParts, mirrorColumn, moveNodes, newPart, rebuild, removeNodes, resetPose, swapBaseLayers} from "./mesh.mjs";

function setLayer(s,p,values) {
    if (s.activeClip) {
        const state = layerState(p,s.project.parts.indexOf(p),s.angle,s.clip,s.time);
        const keys = trackKeys(s.clip,"layers",p.id,true);
        if (!s.autoKey && !atTime(keys,s.time)) throw new EditorError("needKey");
        putKey(keys,s.time,{...state,...values});
    } else if (s.mode === "view") {
        const key = angleKey(p,s.angle);
        if ("visible" in values) Object.assign(key,{hasVisible:true,visible:values.visible});
        if ("order" in values) Object.assign(key,{hasOrder:true,order:values.order});
    } else if ("visible" in values) {
        p.visible = values.visible;
        for (const k of p.angleKeys) if (k.hasVisible) k.visible = values.visible;
    }
}

export function showLayers(s) {
    const project = s.project, view = s.view();
    const query = $("search").value.toLowerCase().trim();
    const layers = [...project.parts].reverse().sort((a,b) => view.states.get(b.id).order-view.states.get(a.id).order);
    const tree = $("layers"), scroll = tree.scrollTop;
    tree.replaceChildren();
    $("count").textContent = layers.length;
    function append(p) {
        const group = p.role === GROUP;
        const visible = view.states.get(p.id).visible;
        const node = el("div","tree"+(p.parent ? " child" : ""));
        node.dataset.id = p.id;
        node.setAttribute("role","treeitem");
        node.setAttribute("aria-selected",s.selected.has(p.id));
        node.classList.toggle("selected",s.selected.has(p.id));
        if (group) {
            const expand = button(t.expand,() => {
                if (s.collapsed.has(p.id)) s.collapsed.delete(p.id);
                else s.collapsed.add(p.id);
                showLayers(s);
            },s.collapsed.has(p.id) && !query ? "right" : "expanded",true);
            node.append(expand);
            node.setAttribute("aria-expanded",!s.collapsed.has(p.id) || !!query);
        }
        const name = button(display(p),e => {
            s.select(p.id,e.metaKey || e.ctrlKey || e.shiftKey);
            s.refresh(false);
        },"",true);
        name.className = "item"+(visible ? "" : " muted");
        if (group) name.append(icon("folder"));
        else {
            const swatch = el("span","chip"+(p.style.hasFill ? "" : " line"));
            swatch.style.background = hex(p.style.hasFill ? p.style.fill : p.style.stroke);
            name.append(swatch);
        }
        name.append(el("span","",display(p)));
        const eye = button(visible ? t.hide : t.show,() => s.edit(() => {
            if (!visible && p.parent && !view.states.get(p.parent).visible)
                setLayer(s,partById(project,p.parent),{visible:true});
            setLayer(s,p,{visible:!visible});
        }),visible ? "eye" : "hidden",true);
        const lock = button(p.locked ? t.unlock : t.lock,() => s.edit(() => {p.locked = !p.locked;}),
            locked(project,p) ? "lock" : "unlocked",true);
        lock.disabled = !p.locked && locked(project,p);
        node.append(name,eye,lock);
        tree.append(node);
    }
    const match = p => !query || display(p).toLowerCase().includes(query) || p.id.toLowerCase().includes(query);
    for (const root of layers.filter(p => !p.parent)) {
        const children = layers.filter(p => p.parent === root.id && (match(root) || match(p)));
        if (!match(root) && !children.length) continue;
        append(root);
        if (query || !s.collapsed.has(root.id)) children.forEach(append);
    }
    tree.scrollTop = scroll;
    const p = s.part, style = p.style;
    $("partName").value = display(p);
    const semantic = $("semantic");
    const hideSemantic = p.role!==GROUP;
    semantic.hidden = hideSemantic;
    if ($("semanticRow")) $("semanticRow").hidden = hideSemantic;
    if (!semantic.hidden) {
        semantic.replaceChildren(new Option(t.customGroup,""));
        for (const [id,key] of Object.entries(groups)) semantic.add(new Option(t[key],id));
        semantic.value = Object.prototype.hasOwnProperty.call(groups,p.id) ? p.id : "";
        semantic.disabled = !s.editable;
        semantic.onchange = () => s.edit(() => {
            const old = s.part.id, id = semantic.value || newId();
            if (old===id) return;
            if (partById(s.project,id)) throw new EditorError("duplicateGroup");
            if (s.part.name===old) s.part.name=id;
            s.part.id=id;
            for (const part of s.project.parts) if (part.parent===old) part.parent=id;
            for (const clip of s.project.animations) for (const track of [...clip.layers,...clip.deforms])
                if (track.part===old) track.part=id;
            s.select(id);
        });
    }
    $("partName").disabled = !s.editable;
    for (const id of ["fill","stroke"]) {
        $(id).value = $(id+"Hex").value = hex(style[id]);
        $(id+"Row").hidden = p.role === GROUP || p.role === MASK;
    }
    $("hasFill").checked = style.hasFill;
    $("hasStroke").checked = style.hasStroke;
    $("width").value = +style.width.toFixed(3);
    $("alpha").value = +(style.alpha*100).toFixed(2);
    $("appearance").querySelector(".two").hidden = p.role === GROUP || p.role === MASK;
    for (const control of $("appearance").querySelectorAll("input")) control.disabled = !s.editable;
}

export function wireAppearance(s, preview) {
    $("search").oninput = () => showLayers(s);
    $("partName").onchange = e => s.edit(() => {s.part.name = e.target.value.trim() || s.part.name;});
    for (const id of ["fill","stroke"]) {
        const change = e => {
            const value = e.target.value.replace(/^#/,"");
            if (!/^[0-9a-f]{6}$/i.test(value)) { showLayers(s); report(new EditorError("badColor")); return; }
            s.edit(() => {s.part.style[id] = parseInt(value,16);});
        };
        let previewing = false;
        $(id).oninput = e => {
            s.part.style[id] = parseInt(e.target.value.slice(1),16);
            $(id+"Hex").value = e.target.value;
            previewing = true;
            preview();
        };
        $(id).onchange = e => { previewing = false; change(e); };
        $(id).onblur = e => { if (previewing) $(id).onchange(e); };
        $(id+"Hex").onchange = change;
    }
    for (const id of ["hasFill","hasStroke"])
        $(id).onchange = e => s.edit(() => {s.part.style[id] = e.target.checked;});
    for (const id of ["width","alpha"]) {
        $(id).onchange = e => {
            const value = e.target.valueAsNumber;
            if (!Number.isFinite(value)) { showLayers(s); report(new EditorError("badNumber")); return; }
            s.edit(() => {s.part.style[id] = id === "alpha" ? clamp(value,0,100)/100 : clamp(value,0,40);});
        };
    }
}

function reorder(s,direction) {
    const view = s.view();
    const sorted = s.project.parts.filter(p => p.parent === s.part.parent && p.role !== GROUP)
        .sort((a,b) => view.states.get(a.id).order-view.states.get(b.id).order);
    const target = sorted[sorted.indexOf(s.part)+direction];
    if (!target || s.part.role === GROUP || locked(s.project,target)) return;
    if (s.mode === "base") return swapBaseLayers(s.project,s.part,target);
    const order = view.states.get(s.partId).order;
    setLayer(s,s.part,{order:view.states.get(target.id).order+direction});
    setLayer(s,target,{order});
}

function discardParts(s,ids) {
    const project = s.project;
    if (project.parts.some(p => ids.has(p.id) && locked(project,p))) throw new EditorError("locked");
    if (project.asset.clips.some(c => c.op === 2 && ids.has(c.mask))) throw new EditorError("usedMask");
    project.parts = project.parts.filter(p => !ids.has(p.id));
    if (!project.parts.length) throw new EditorError("lastLayer");
    for (const clip of project.animations) {
        for (const type of ["layers","deforms"]) clip[type] = clip[type].filter(track => !ids.has(track.part));
    }
    s.select(project.parts[project.parts.length-1].id);
}

function options(s) {
    const soft = field(t.soft,input(s.soft,v => {s.soft = v; s.refresh(false);}));
    const radius = field(t.radius,input(s.radius,v => {s.radius = v; s.refresh(false);},1,999));
    const mirror = field(t.symmetric,input(s.part.mirror,v => s.edit(() => {s.part.mirror = v;})));
    const reset = button(t.resetBase,() => s.edit(() => {
        for (const n of s.part.nodes) n.setup = zero();
        $("dialog").close();
    }));
    const rebuildMesh = button(t.rebuild,() => s.edit(() => {
        rebuild(s.project,s.part);
        s.nodes.clear();
        $("dialog").close();
    }));
    mirror.querySelector("input").disabled = reset.disabled = rebuildMesh.disabled = !s.editable;
    const copy = button(t.copyNodes,() => {
        if (!s.nodes.size) return;
        const points = pose(s.part,frame(s.project,s.angle)).nodes;
        s.clipboard = {id:s.partId,count:points.length,points:[...s.nodes].map(i => [i,points[i]])};
        $("dialog").close();
        status("copied");
    });
    copy.disabled = !s.nodes.size;
    const paste = button(t.pasteNodes,() => s.edit(() => {
        const view = frame(s.project,s.angle), points = pose(s.part,view).nodes;
        const delta = points.map(zero);
        for (const [i,p] of s.clipboard.points) delta[i] = sub(p,points[i]);
        moveNodes(s.project,s.part,view,"view",delta);
        $("dialog").close();
    }));
    paste.disabled = !s.editable || s.clipboard?.id !== s.partId || s.clipboard.count !== s.part.nodes.length;
    dialog(t.options,soft,radius,mirror,row(copy,paste),reset,rebuildMesh);
}

export function layerActions(s) {
    return {
        options:() => options(s),
        pin:() => {
            const slot = select(views.map((key,i) => [i,t[key]]),4,() => {});
            const pin = button(t.apply,() => s.edit(() => {
                s.project.monitors[+slot.value] = [...s.angle];
                $("dialog").close();
            }));
            const reset = button(t.resetViews,() => s.edit(() => {
                s.project.monitors = clone(grid);
                $("dialog").close();
            }));
            dialog(t.pin,field(t.nine,slot),pin,reset);
        },
        add:() => {
            const create = role => s.edit(() => {
                const p = newPart(role === 3 ? t.shape : t.line,role,s.project.asset.center);
                p.parent = s.part.role === GROUP && s.editable ? s.partId : s.part.parent;
                if (locked(s.project,p)) p.parent = "";
                s.collapsed.delete(p.parent);
                s.project.parts.push(p);
                fitGroup(s.project,p.parent);
                s.select(p.id);
                $("dialog").close();
            });
            dialog(t.add,button(t.shape,() => create(3),"plus"),button(t.line,() => create(4),"connect"));
        },
        group:() => s.edit(() => {
            const parts = s.project.parts.filter(p => s.selected.has(p.id));
            if (parts.some(p => locked(s.project,p))) throw new EditorError("locked");
            const g = groupParts(s.project,parts,t.groupName);
            s.collapsed.delete(g.id);
            s.select(g.id);
        }),
        ungroup:() => s.edit(() => {
            if (s.part.role !== GROUP) { s.part.parent = ""; return; }
            const members = s.project.parts.filter(p => p.parent === s.partId);
            if (members.some(p => locked(s.project,p))) throw new EditorError("locked");
            for (const child of members) child.parent = "";
            discardParts(s,new Set([s.partId]));
            if (members.length) s.select(members[0].id);
        }),
        duplicate:() => s.edit(() => {
            const copy = clone(s.part);
            copy.id = newId();
            copy.name += " · " + t.copy;
            if (copy.role <= 2) copy.role = 3;
            for (const node of copy.nodes) node.setup = add(node.setup,[6,6]);
            for (const k of copy.angleKeys) if (k.hasOrder) k.order++;
            s.project.parts.splice(s.project.parts.indexOf(s.part)+1,0,copy);
            fitGroup(s.project,copy.parent);
            s.select(copy.id);
        }),
        delete:() => {
            const ids = new Set(s.selected);
            for (const p of s.project.parts) if (ids.has(p.parent)) ids.add(p.id);
            if (ids.size > 1 && !confirm(t.deleteMany)) return;
            s.edit(() => discardParts(s,ids));
        },
        up:() => s.edit(() => reorder(s,1)),
        down:() => s.edit(() => reorder(s,-1)),
        removePoint:() => s.edit(() => {removeNodes(s.project,s.part,s.nodes); s.nodes.clear();}),
        resetPose:() => s.edit(() => {
            resetPose(s.part,s.angle);
            if (s.part.role === GROUP) for (const p of s.layerTargets()) resetPose(p,s.angle);
        }),
        mirror:() => s.edit(() => {
            const column = gridIndex(s.angle)%3;
            if (column !== 0 && column !== 2) return;
            // Only the meshes picked in the layer list are mirrored, so one ear can be fixed
            // without dragging every other layer on that column with it.
            for (const p of s.layerTargets()) mirrorColumn(p,column);
        }),
        copyPose:() => {
            const source = select(views.map((key,i) => [i,t[key]]),4,() => {});
            const every = input(false,() => {});
            dialog(t.copyPose,field(t.from,source),field(t.allLayers,every),button(t.apply,() => s.edit(() => {
                const from = s.project.monitors[+source.value];
                const targets = every.checked ? s.project.parts.filter(p => !locked(s.project,p)) : s.layerTargets();
                if (!same(from,s.angle)) for (const p of targets) copyPose(s.project,p,from,s.angle);
                $("dialog").close();
            })));
        }
    };
}


const groups = {skin:"skinGroup",eye_left:"leftEyeGroup",eye_right:"rightEyeGroup",
    arm_left:"leftArmGroup",arm_right:"rightArmGroup",masks:"masksGroup",preview_cat:"previewGroup",
    accessory:"accessoryGroup",accessory_back:"backGroup",accessory_front:"frontGroup"};
function display(p) {
    if (p.name !== p.id) return p.name;
    if (Object.prototype.hasOwnProperty.call(groups,p.id)) return t[groups[p.id]];
    return /^shape_[0-9]+$/.test(p.id) ? t.shapeLabel+" "+p.id.slice(6) : p.name;
}
