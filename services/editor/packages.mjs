import {t} from "./language.mjs";
import {$, button, dialog, el, field, row, status} from "./ui.mjs";
import {EditorError, asError} from "./errors.mjs";
import {parseProject, serialize} from "./project.mjs";

const binary = "application/octet-stream";
export const packType = {description:"CatsWok",accept:{[binary]:[".catplugins"]}};

export function download(blob,name) {
    const a = document.createElement("a");
    a.href = URL.createObjectURL(blob);
    a.download = name;
    document.body.append(a);
    try { a.click(); }
    finally {
        a.remove();
        setTimeout(() => URL.revokeObjectURL(a.href),30000);
    }
}

async function encode(file) {
    if (file.size > 72*1024*1024) throw new EditorError("packLimit");
    return new Promise((resolve,reject) => {
        const reader = new FileReader();
        reader.onload = () => resolve(reader.result.split(",")[1]);
        reader.onerror = () => reject(new EditorError("readFailed"));
        reader.readAsDataURL(file);
    });
}

async function api(action,data) {
    let response;
    try {
        response = await fetch("/plugin/"+action,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(data)});
    } catch (error) { throw asError(error,"offline"); }
    if (!response.headers.get("content-type")?.startsWith("application/json")) throw new EditorError("requestFailed");
    const result = await response.json();
    if (!response.ok) throw new EditorError(result.error || "badPack");
    return result;
}

export async function openPack(file,handle,replace) {
    const archive = await encode(file);
    const result = await api("open",{archive});
    if (!result.assets.length) throw new EditorError("noEditableAsset");
    const choose = async ({token,fields}) => {
        const {project} = await api("open",{archive,selected:token});
        $("dialog").close();
        replace(parseProject(JSON.stringify(project)),{archive,handle,fields:{...result.meta,...fields}});
    };
    if (result.assets.length===1) return choose(result.assets[0]);
    const lang = document.documentElement.lang.startsWith("zh") ? "zh" : "en";
    dialog(t.packChoose,...result.assets.map(a => button(a.fields[lang]+" · "+a.token,() => choose(a))));
}

function defaults(s) {
    const p = s.project;
    const key = p.asset.category+"/"+p.name;
    const meta = s.labels?.[key] ?? {};
    const slug = p.name.toLowerCase().replace(/[^a-z0-9-]+/g,"-").replace(/^-+|-+$/g,"").slice(0,48) || "my-cat";
    const kind = meta.kind || (p.parts.some(x => x.id==="skin") ? "character" : "hat");
    return {id:slug,asset:slug,version:"1.0.0",license:"MIT",author:"",url:"",kind,
        zh:p.name,en:p.name,descZh:"",descEn:"",armMode:"builtin-ik",layerSplit:"auto-preview",...meta};
}

async function write(s,fields,base,as) {
    if (s.saving) return;
    const request = s.request, text = serialize(s.project);
    const filename = fields.id+".catplugins";
    let handle = as ? null : base?.handle;
    const archive = base?.archive;
    s.saving = true;
    try {
        const payload = {fields,project:JSON.parse(text),archive,fork:as};
        let result = await api("save",payload);
        if (!handle && window.showSaveFilePicker)
            handle = await window.showSaveFilePicker({suggestedName:filename,types:[packType]});
        if (handle) {
            const existing = await handle.getFile();
            if (existing.size) {
                const current = await encode(existing);
                if (archive && (current!==archive || (as && fields.id!==base.fields.id)))
                    throw new EditorError("changedPack");
                if (!archive || as)
                    result = await api("save",{...payload,archive:current,fork:false});
                if (await encode(await handle.getFile())!==current) throw new EditorError("changedPack");
            }
        }
        const bytes = Uint8Array.from(atob(result.archive),c => c.charCodeAt(0));
        const blob = new Blob([bytes],{type:binary});
        if (handle) {
            const stream = await handle.createWritable();
            try { await stream.write(blob); await stream.close(); }
            catch (error) { await stream.abort().catch(() => {}); throw error; }
        } else download(blob,filename);
        if (request!==s.request) return;
        fields.version = result.version;
        s.pack = {archive:result.archive,handle,fields};
        s.title = handle?.name ?? filename;
        s.saved = text;
        $("dialog").close();
        s.refresh();
        status(() => t.packSaved+" · "+fields.id+" "+result.version);
    } catch (error) {
        if (error.name!=="AbortError") throw asError(error,"saveFailed");
    } finally { s.saving = false; }
}

export function save(s,as) {
    if (s.pack && !as) return write(s,{...s.pack.fields},s.pack,false);
    let base = s.pack;
    const fields = {...(base?.fields ?? defaults(s))};
    const grid = el("div","pack-grid");
    const controls = {};
    function add(key,label,options) {
        const input = controls[key] = el(options ? "select" : "input");
        if (options) for (const [value,name] of Object.entries(options)) input.add(new Option(name,value));
        input.id = "pack-"+key;
        input.value = fields[key] ?? "";
        input.oninput = () => { fields[key]=input.value; update(); };
        grid.append(field(label,input));
    }
    add("id",t.packId);
    add("version",t.packVersion);
    add("author",t.authorName);
    add("url",t.authorUrl);
    add("license",t.packLicense);
    add("asset",t.assetId);
    add("kind",t.packKind,{character:t.packCharacter,hat:t.packHat,wok:t.packWok,spatula:t.packSpatula});
    add("armMode",t.armMode,{"builtin-ik":t.ikArms,"mesh-arms":t.meshArms});
    add("layerSplit",t.layerSplit,{"auto-preview":t.autoSplit,"front-only":t.frontOnly,"back-only":t.backOnly,groups:t.groupSplit});
    add("zh",t.nameZh); add("en",t.nameEn); add("descZh",t.descZh); add("descEn",t.descEn);
    function update() {
        controls.armMode.parentElement.hidden = fields.kind!=="character";
        controls.layerSplit.parentElement.hidden = fields.kind!=="hat";
    }
    update();
    const attached = el("small","",base ? base.fields.id+" "+base.fields.version : "");
    const attach = button(t.packAttach,() => {
        const picker = el("input");
        picker.type = "file";picker.accept = ".catplugins";
        picker.onchange = async () => {
            try {
                const archive = await encode(picker.files[0]);
                const {meta} = await api("open",{archive});
                base = {archive,fields:meta};
                for (const [key,value] of Object.entries(meta)) controls[key].value=fields[key]=value;
                attached.textContent = t.packAttached+" · "+meta.id+" "+meta.version;
            } catch (error) { const {report}=await import("./ui.mjs"); report(asError(error,"badPack")); }
        };
        picker.click();
    });
    const submit = button(t.savePack,() => write(s,{...fields},base,as),"save");
    submit.id = "pack-submit";submit.classList.add("primary");
    dialog(t.packSettings,grid,el("small","pack-hint",t.packHint),attached,row(attach,submit));
}
