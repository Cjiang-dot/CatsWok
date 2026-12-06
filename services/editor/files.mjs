import {t} from "./messages.mjs";
import {$, status} from "./ui.mjs";
import {maxBytes, parseProject, serialize} from "./project.mjs";
import {draw, fit} from "./render.mjs";

export const views = [t.upLeft,t.upView,t.upRight,t.leftView,t.front,t.rightView,t.downLeft,t.downView,t.downRight];
const types = [{description:"CatKitchenMesh",accept:{"application/json":[".catmesh"]}}];

async function get(path) {
    const response = await fetch(path);
    if (!response.ok) throw Error(response.statusText);
    return response;
}

export async function initLibrary(s) {
    const names = await (await get("/projects")).json();
    for (const [i,name] of names.entries()) $("library").add(new Option(name + ".catmesh",String(i)));
    s.models = await Promise.all(Array.from({length:5},async (_,i) =>
        parseProject(await (await get("/models/"+i)).text())));
    for (const [i,model] of s.models.entries()) $("skin").add(new Option(model.name,String(i)));
    await openLibrary(s,"0");
}

function replace(s,project,title,slot,handle) {
    if (s.dirty && !confirm(t.discard)) {
        $("library").value = s.slot;
        return;
    }
    s.load(project,title,handle);
    s.slot = slot;
    $("library").querySelector("[value=local]")?.remove();
    if (slot === "local") $("library").add(new Option(title,slot));
    $("library").value = slot;
    $("search").value = "";
    s.refresh();
    status(t.ready);
}

export async function openLibrary(s,slot) {
    const request = s.request = Symbol();
    $("library").value = s.slot ?? slot;
    const project = parseProject(await (await get("/projects/"+slot)).text());
    if (request === s.request) replace(s,project,project.name+".catmesh",slot,null);
}

export async function openFile(s,file,handle = null) {
    if (!file) return;
    if (file.size > maxBytes) throw Error("16 MiB");
    const request = s.request = Symbol();
    const project = parseProject(await file.text());
    if (request === s.request) replace(s,project,file.name,"local",handle);
}

export async function pick(s) {
    if (!window.showOpenFilePicker) return $("file").click();
    const [handle] = await window.showOpenFilePicker({types});
    await openFile(s,await handle.getFile(),handle);
}

function download(blob,name) {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = name;
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href),30000);
}

export async function save(s,as) {
    if (s.saving) return;
    const text = serialize(s.project), request = s.request;
    let handle = as ? null : s.handle;
    s.saving = true;
    try {
        if (!handle && window.showSaveFilePicker)
            handle = await window.showSaveFilePicker({suggestedName:s.title,types});
        if (handle) {
            const stream = await handle.createWritable();
            try { await stream.write(text); await stream.close(); }
            catch (e) { await stream.abort().catch(() => {}); throw e; }
        } else download(new Blob([text],{type:"application/json"}),s.title);
        if (s.request !== request) return;
        if (handle) {
            s.title = handle.name;
            s.handle = handle;
            s.slot = "local";
            $("library").querySelector("[value=local]")?.remove();
            $("library").add(new Option(s.title,"local"));
            $("library").value = "local";
        }
        s.saved = text;
        s.refresh();
        status(handle ? t.saved : t.downloaded);
    } finally { s.saving = false; }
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
            ctx.fillText(views[i],14,22);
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
    if (!image) throw Error("PNG");
    download(image,name);
    status(t.downloaded);
}
