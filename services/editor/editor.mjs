import {preference, t, useLanguage} from "./language.mjs";
import {asError, EditorError} from "./errors.mjs";
import {$, all, button, dialog, el, icon, initialize, localize, report, status} from "./ui.mjs";
import {Session} from "./session.mjs";
import {Stage} from "./stage.mjs";
import {initLibrary, openLibrary, openFile, pick, save, exportMesh, localizeLibrary, exportPng} from "./files.mjs";
import {showLayers, wireAppearance, layerActions} from "./layers.mjs";
import {showRig, showTimeline, updateTime, putFrame} from "./animation.mjs";
import {atTime, demoAngle, demoDuration, turnAngle} from "./motion.mjs";
import {clamp, gridIndex} from "./geometry.mjs";
import {GROUP} from "./project.mjs";

initialize();
const s = new Session();
const stage = new Stage(s,changeAngle);
const control = action => document.querySelector('[data-act="'+action+'"]');
const shortcuts = () => [
    ["V / B / R / S",t.transforms],["A / C",t.topology],["Del",t.removePoint],["O",t.soft],
    ["Shift",t.multi],["Space",t.pan],["F",t.fit],["M",t.mesh],["Ctrl / ⌘ G",t.group],
    ["Ctrl / ⌘ Z",t.undo],["Ctrl / ⌘ Shift Z",t.redo],["Ctrl / ⌘ O",t.open],["Ctrl / ⌘ S",t.save]
];

const backdropKey = "catswok_editor_backdrop";
function setBackdrop(name, persist = false) {
    const valid = ["checker","paper","dark"].includes(name) ? name : "checker";
    $("stage").dataset.backdrop = valid;
    for (const b of all(".backdrops button")) reflect(b,b.dataset.backdrop === valid);
    if (persist) { try { localStorage.setItem(backdropKey,valid); } catch {} }
}
try { setBackdrop(localStorage.getItem(backdropKey) || "checker"); } catch { setBackdrop("checker"); }

window.addEventListener("error",e => report(e.error ?? new EditorError("loadFailed")),true);
window.addEventListener("unhandledrejection",e => report(e.reason));

function panel(name) {
    document.querySelector("main").dataset.panel = name;
    for (const b of all("#mobile button")) b.classList.toggle("active",b.dataset.panel === name);
    // Hidden mobile panels have zero width. Older browsers need an explicit
    // repaint when a panel becomes visible without a window resize.
    if (!window.ResizeObserver && s.project) {
        stage.draw();
        stage.thumbnails();
    }
}

function setTool(tool) {
    s.tool = tool;
    if (tool === "box") s.mesh = true;
    if (tool === "addPoint" || tool === "connect") {
        s.mesh = true;
        s.nodes.clear();
    }
    status(tool);
    s.refresh(false);
}

function changeAngle(angle, jumped = true, preview = false) {
    s.playing = "";
    if (s.activeClip && !s.autoKey && !atTime(s.trackKeys("views"),s.time)) {
        report(new EditorError("needKey"));
        stage.draw();
        return;
    }
    s.angle = angle;
    if (jumped) s.springs.jump();
    if (preview) return stage.draw();
    if (s.activeClip) s.edit(() => putFrame(s,"views"));
    else s.refresh(false);
}

function togglePlayback(mode) {
    if (s.playing === "demo") s.angle = [0,0];
    s.playing = s.playing === mode ? "" : mode;
    s.springs.jump();
    if (s.playing === "demo") {
        if (s.activeClip) s.mode = "base";
        panel("center");
        s.sway = true;
        s.angle = [0,0];
        s.springs.reset();
        stage.draw();
        stage.focusSprings();
    }
    s.started = null;
    s.refresh(false);
}

const actions = {
    ...layerActions(s),
    undo:() => s.history(false), redo:() => s.history(true),
    open:() => pick(s), save:() => save(s,false), saveAs:() => save(s,true),
    close:() => $("dialog").close(),
    export:() => dialog(t.export,button(t.savePack,() => save(s,true),"save"),button(t.meshFile,() => {$("dialog").close();return exportMesh(s);},"file"),...[false,true].map(nine =>
        button(nine ? t.sheet : t.png,() => {
            $("dialog").close();
            return exportPng(s,nine).catch(e => report(asError(e,"exportFailed")));
        },nine ? "grid" : "export"))),
    fit:() => {s.fit(); stage.draw();},
    plus:() => stage.zoom(1.25), minus:() => stage.zoom(.8),
    soft:() => {s.soft = !s.soft; s.refresh(false); status(() => t.soft+" · "+(s.soft ? t.on : t.off));},
    mesh:() => {s.mesh = !s.mesh; s.refresh(false);},
    home:() => changeAngle([0,0]),
    play:() => togglePlayback("turn"),
    demo:() => togglePlayback("demo"),
    help:() => dialog(t.shortcuts,...shortcuts().map(([key,label]) => {
        const line = el("div","shortcut",label);
        line.append(el("kbd","",key));
        return line;
    }))
};

function reflect(button,active) {
    button.classList.toggle("active",active);
    button.setAttribute("aria-pressed",String(active));
}

function refresh(previews = true) {
    if (!s.project) return;
    s.drafts?.sync(s);
    $("dirty").textContent = s.dirty ? "●" : "";
    document.title = (s.dirty ? "• " : "")+s.title+" · CatsWok";
    for (const b of all("[data-mode]")) reflect(b,b.dataset.mode === s.mode);
    for (const b of all("[data-tool]")) reflect(b,b.dataset.tool === s.tool);
    for (const b of all("[data-tab]")) reflect(b,b.dataset.tab === s.tab);
    $("monitor").hidden = s.tab !== "monitor";
    $("rig").hidden = s.tab !== "rig";
    $("showCat").checked = s.showCat;
    $("skin").hidden = s.project.asset.vector;
    if ($("skinRow")) $("skinRow").hidden = s.project.asset.vector;
    $("skin").disabled = !s.showCat;
    $("skin").value = s.project.skin;
    $("showCat").parentElement.hidden = s.project.asset.vector && !s.project.parts.some(p => p.id === "preview_cat");
    $("sway").checked = s.sway;
    $("sway").disabled = !s.animated;
    control("demo").disabled = !s.animated;
    control("demo").replaceChildren(icon("wave"),s.playing === "demo" ? t.pause : t.demo);
    control("play").replaceChildren(icon(s.playing ? "pause" : "play"),s.playing ? t.pause : t.turn);
    control("undo").disabled = !s.past.length;
    control("redo").disabled = !s.future.length;
    // The mirror works on the picked layers only, so it needs a side view and a selection.
    control("mirror").disabled = ![0,2].includes(gridIndex(s.angle)%3) || !s.layerTargets().length;
    for (const key of ["delete","up","down","group","duplicate","resetPose","removePoint","ungroup"])
        control(key).disabled = !s.editable;
    control("duplicate").disabled ||= s.part.role === GROUP;
    control("removePoint").disabled ||= !s.nodes.size;
    control("ungroup").disabled ||= s.part.role !== GROUP && !s.part.parent;
    reflect(control("soft"),s.soft);
    reflect(control("mesh"),s.mesh);
    showLayers(s);
    showRig(s);
    showTimeline(s,() => stage.draw());
    stage.draw();
    if (previews) stage.thumbnails();
    schedule();
}
s.refresh = refresh;

function switchLanguage(choice,save) {
    useLanguage(choice,save);
    $("language").value = preference;
    localize();
    localizeLibrary(s);
    s.refresh(false);
}
$("language").value = preference;
$("language").onchange = e => switchLanguage(e.target.value,true);
window.addEventListener("languagechange",() => {
    if (preference !== "auto") return;
    const update = () => switchLanguage("auto",false);
    if ($("dialog").open) $("dialog").addEventListener("close",update,{once:true});
    else update();
});

document.addEventListener("click",e => {
    const b = e.target.closest("button");
    if (!b || b.disabled || !s.project) return;
    const {act,mode,tool,tab,panel:target,backdrop} = b.dataset;
    if (act) {
        try { Promise.resolve(actions[act]()).catch(report); }
        catch (e) { report(e); }
    }
    if (backdrop) setBackdrop(backdrop,true);
    if (target) panel(target);
    if (tool) setTool(tool);
    if (mode) {
        s.playing = "";
        s.mode = mode;
        if (mode === "animation") {
            s.tab = "rig";
            s.seek(s.time);
        } else s.tab = "monitor";
        status(mode === "base" ? "modeBaseHint" : mode === "view" ? "modeViewHint" : "modeAnimHint");
        refresh();
    }
    if (tab) { s.tab = tab; refresh(); }
});

wireAppearance(s,() => {stage.draw(); stage.thumbnails();});
$("showCat").onchange = e => {s.showCat = e.target.checked; refresh();};
$("skin").onchange = e => s.edit(() => {s.project.skin = +e.target.value;});
$("sway").onchange = e => {s.sway = e.target.checked; s.springs.reset(); refresh(false);};
$("library").onchange = e => openLibrary(s,e.target.value).catch(report);
$("file").onchange = e => {
    const file = e.target.files[0];
    e.target.value = "";
    return openFile(s,file).catch(report);
};
for (const [i,id] of ["x","y"].entries()) {
    $(id).onchange = e => {
        const angle = [...s.angle];
        if (!Number.isFinite(e.target.valueAsNumber)) {
            e.target.value = angle[i].toFixed(3);
            return report(new EditorError("badNumber"));
        }
        angle[i] = clamp(e.target.valueAsNumber,-1,1);
        e.target.value = angle[i].toFixed(3);
        changeAngle(angle);
    };
}
window.addEventListener("dragover",e => e.preventDefault());
window.addEventListener("drop",e => {
    e.preventDefault();
    if (!stage.drag) openFile(s,e.dataTransfer.files[0]).catch(report);
});
window.addEventListener("beforeunload",e => {
    if (s.dirty) { e.preventDefault(); e.returnValue = ""; }
});
window.addEventListener("keydown",e => {
    if (!s.project || $("dialog").open || e.isComposing) return;
    if (e.key === "Escape" && stage.drag) {stage.end({pointerId:stage.drag.pointer},true); return;}
    if (stage.drag) return;
    const key = e.key.toLowerCase(), command = e.ctrlKey || e.metaKey;
    const field = e.target.matches("input,select,textarea");
    if (field && !(command && ["s","o"].includes(key))) return;
    if (command) {
        const action = {z:e.shiftKey ? "redo" : "undo",y:"redo",s:e.shiftKey ? "saveAs" : "save",o:"open",g:"group"}[key];
        if (action) {e.preventDefault(); control(action).click();}
        return;
    }
    if (e.altKey) return;
    const tool = {v:"move",b:"box",r:"rotate",s:"scale",a:"addPoint",c:"connect"}[key];
    if (tool) setTool(tool);
    if (key === "f") actions.fit();
    if (key === "m") actions.mesh();
    if (key === "o") actions.soft();
    if (key === "delete" || key === "backspace") {e.preventDefault(); control("removePoint").click();}
    if (key === "escape") {s.nodes.clear(); s.playing = ""; s.springs.jump(); refresh(false);}
    if (key === " ") {e.preventDefault(); if (!e.repeat) stage.setSpace(true);}
});
window.addEventListener("keyup",e => {if (e.key === " ") stage.setSpace(false);});
window.addEventListener("blur",() => stage.setSpace(false));

let raf = 0, previous = 0;
function schedule() {
    if (!raf && (s.playing || s.sway && s.animated)) {
        previous = null;
        raf = requestAnimationFrame(tick);
    }
}
function tick(now) {
    const dt = previous === null ? 0 : Math.min(.05,Math.max(0,(now-previous)/1000));
    previous = now;
    if (s.started == null) s.started = now;
    const elapsed = Math.max(0,(now-s.started)/1000);
    let finished = false;
    let jumped = false;
    if (s.playing === "clip") {
        let time = s.time+dt;
        if (time >= s.clip.duration) {
            finished = !s.clip.loop;
            jumped = s.clip.loop;
            time = finished ? s.clip.duration : time%s.clip.duration;
        }
        s.seek(time);
        updateTime(s);
    } else if (s.playing === "turn") {
        s.angle = turnAngle(elapsed);
    } else if (s.playing === "demo") {
        jumped = elapsed >= 4 && (s.angle[0] !== 0 || s.angle[1] !== 0);
        s.angle = demoAngle(elapsed);
        finished = elapsed >= demoDuration;
    }
    if (!stage.drag && s.sway && s.animated) s.springs.step(s.project,s.angle,dt,now/1000,jumped);
    if (finished) {s.playing = ""; refresh();}
    if (!stage.drag && (s.playing || s.sway && s.animated)) stage.draw();
    raf = s.playing || s.sway && s.animated ? requestAnimationFrame(tick) : 0;
}

initLibrary(s).catch(e => report(asError(e,"loadFailed")));
