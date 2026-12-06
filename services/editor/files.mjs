import {packType,openPack,download} from "./packages.mjs";
export {save} from "./packages.mjs";
import {t} from "./language.mjs";
import {$, button, dialog, el, report, row, status} from "./ui.mjs";
import {asError, EditorError} from "./errors.mjs";
import {Drafts} from "./drafts.mjs";
import {maxBytes, parseProject, serialize} from "./project.mjs";
import {draw, fit} from "./render.mjs";

export const views = ["upLeft","upView","upRight","leftView","front","rightView","downLeft","downView","downRight"];
const binary = "application/octet-stream";
const types = [packType,{description:"CatKitchenMesh",accept:{[binary]:[".catmesh"]}}];

async function get(path) {
    let response;
    try { response = await fetch(path); }
    catch (e) { throw asError(e,"offline"); }
    if (!response.ok) throw new EditorError(response.status===404 ? "notFound" : response.status===403 ? "forbidden" : "requestFailed");
    try { return await response.text(); }
    catch (e) { throw asError(e,"loadFailed"); }
}

export function localizeLibrary(s) {
    const lang = document.documentElement.lang.startsWith("zh") ? "zh" : "en";
    for (const opt of $("library").options) {
        const key = s.names?.[Number(opt.value)];
        if (key) opt.textContent = s.labels[key]?.[lang] ?? key;
    }
    for (const [i,model] of (s.models ?? []).entries())
        $("skin").options[i].textContent = s.labels["character/"+model.name]?.[lang] ?? model.name;
}

export async function initLibrary(s) {
    s.labels = JSON.parse(await get("/project-labels"));
    const names = s.names = JSON.parse(await get("/projects"));
    for (const [i,name] of names.entries()) $("library").add(new Option(name + ".catmesh",String(i)));
    s.models = await Promise.all(Array.from({length:5},async (_,i) =>
        parseProject(await get("/models/"+i))));
    for (const [i,model] of s.models.entries()) $("skin").add(new Option(model.name,String(i)));
    localizeLibrary(s);
    s.drafts = new Drafts(error => report(asError(error,"draftUnavailable")));
    const drafts = await s.drafts.open();
    await openLibrary(s,"0");
    if (drafts.length) offerRecovery(s,drafts);
}

function offerRecovery(s,drafts) {
    const rows = drafts.map(draft => {
        const recover = button(t.recover,() => {
            const project = parseProject(draft.text);
            $("dialog").close();
            replace(s,project,draft.title,"local",null,draft);
        });
        const discard = button(t.deleteDraft,() => {
            if (!confirm(t.confirmDeleteDraft)) return;
            s.drafts.remove(draft.id);
            line.remove();
            if (!$("dialogBody").querySelector(".draft")) $("dialog").close();
        },"trash",true);
        const line = row(el("span","",draft.title+" · "+new Date(draft.updated).toLocaleString(document.documentElement.lang)),recover,discard);
        line.classList.add("draft");
        return line;
    });
    dialog(t.drafts,...rows);
}

function replace(s,project,title,slot,handle,draft = null,pack = null) {
    if (s.dirty && !confirm(t.discard)) {
        $("library").value = s.slot;
        return;
    }
    s.pack = pack;
    s.load(project,title,handle);
    if (draft) {
        s.saved = null;
        s.drafts.resume(draft);
    }
    s.slot = slot;
    $("library").querySelector("[value=local]")?.remove();
    if (slot === "local") $("library").add(new Option(title,slot));
    $("library").value = slot;
    $("search").value = "";
    status("ready");
    s.refresh();
}

export async function openLibrary(s,slot) {
    const request = s.request = Symbol();
    $("library").value = s.slot ?? slot;
    const project = parseProject(await get("/projects/"+slot));
    if (request === s.request) replace(s,project,project.name+".catmesh",slot,null);
}

export async function openFile(s,file,handle = null) {
    if (!file) return;
    if (/\.catplugins$/i.test(file.name)) {
        const request = s.request = Symbol();
        return openPack(file,handle,(project,pack) => {
            if (request===s.request) replace(s,project,file.name,"local",null,null,pack);
        });
    }
    if (file.size > maxBytes) throw new EditorError("tooLarge");
    const request = s.request = Symbol();
    let text;
    try { text = await file.text(); }
    catch (e) { throw asError(e,"readFailed"); }
    const project = parseProject(text);
    if (request === s.request) replace(s,project,file.name,"local",handle);
}

export async function pick(s) {
    if (!window.showOpenFilePicker) return $("file").click();
    try {
        const [handle] = await window.showOpenFilePicker({types});
        await openFile(s,await handle.getFile(),handle);
    } catch (e) {
        if (e.name !== "AbortError") throw asError(e,"readFailed");
    }
}

export function exportMesh(s) {
    const text = serialize(s.project);
    download(new Blob([text],{type:binary}),s.project.name+".catmesh");
    s.saved = text;
    s.refresh();
    status("downloaded");
}

export async function exportPng(s,nine) {
    const canvas = document.createElement("canvas");
    canvas.width = nine ? 1200 : 600;
    canvas.height = nine ? 1080 : 600;
    const ctx = canvas.getContext("2d");
    const name = s.project.name + (nine ? "-9" : "") + ".png";
    const asset = s.project.asset.vector ? s.project.asset : {size:[274,247],center:[191,107]};
    if (nine) {
        ctx.fillStyle = "#faf7f0";
        ctx.fillRect(0,0,canvas.width,canvas.height);
    }
    for (let i = 0; i < (nine ? 9 : 1); i++) {
        const w = nine ? 400 : 600, h = nine ? 332 : 600;
        ctx.save();
        ctx.translate(i%3*400,Math.floor(i/3)*360);
        if (nine) {
            ctx.fillStyle = "#77736c";
            ctx.font = "14px sans-serif";
            ctx.fillText(t[views[i]],14,22);
            ctx.translate(0,26);
        }
        ctx.beginPath();
        ctx.rect(0,0,w,h);
        ctx.clip();
        fit(ctx,asset,w,h);
        ctx.translate(...asset.center);
        ctx.scale(.94,.94);
        ctx.translate(-asset.center[0],-asset.center[1]);
        draw(ctx,s.project,nine ? s.view(s.project.monitors[i],false) : s.view(),s.options);
        ctx.restore();
    }
    const image = await new Promise(resolve => canvas.toBlob(resolve));
    if (!image) throw new EditorError("exportFailed");
    download(image,name);
    status("downloaded");
}
