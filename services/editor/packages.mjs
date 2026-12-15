import {t} from "./language.mjs";
import {$, button, dialog, el, field, report, row, status} from "./ui.mjs";
import {EditorError, asError} from "./errors.mjs";
import {parseProject, serialize} from "./project.mjs";

const binary = "application/octet-stream";
const creatorKey = "catswok_editor_creator";
export const packType = {description:"CatsWok",accept:{[binary]:[".catplugins"]}};

const licenses = [
    ["CC-BY-NC-4.0","licenseCcByNc","licenseCcByNcDesc"],
    ["CC-BY-4.0","licenseCcBy","licenseCcByDesc"],
    ["CC-BY-ND-4.0","licenseCcByNd","licenseCcByNdDesc"],
    ["CC0-1.0","licenseCc0","licenseCc0Desc"],
    ["MIT","licenseMit","licenseMitDesc"],
    ["All-Rights-Reserved","licenseAllRights","licenseAllRightsDesc"]
];

function savedCreator() {
    try { return JSON.parse(localStorage.getItem(creatorKey) || "{}"); }
    catch { return {}; }
}
function rememberCreator({author,url,license}) {
    try { localStorage.setItem(creatorKey,JSON.stringify({author,url,license})); }
    catch {}
}
function toSlug(text) {
    return text.toLowerCase().replace(/[^a-z0-9-]+/g,"-").replace(/^-+|-+$/g,"").slice(0,48);
}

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
    const creator = savedCreator();
    const slug = toSlug(p.name) || "my-cat";
    const kind = meta.kind || (p.parts.some(x => x.id==="skin") ? "character" : "hat");
    return {id:slug,asset:slug,version:"1.0.0",license:creator.license || "CC-BY-NC-4.0",
        author:creator.author || "",url:creator.url || "",kind,
        zh:p.name,en:p.name,descZh:"",descEn:"",armMode:"builtin-ik",layerSplit:"auto-preview",...meta};
}

function normalizeFields(raw) {
    const out = {...raw};
    for (const key of ["id","asset","version","author","url","license"]) out[key] = (out[key] ?? "").trim();
    if (out.url && !/^[a-z][a-z0-9+.-]*:/i.test(out.url) && out.url.includes(".")) out.url = "https://" + out.url;
    const zh = (out.zh ?? "").trim(), en = (out.en ?? "").trim();
    out.zh = zh || en;
    out.en = en || zh;
    const descZh = (out.descZh ?? "").trim(), descEn = (out.descEn ?? "").trim();
    out.descZh = descZh || descEn;
    out.descEn = descEn || descZh;
    return out;
}

async function write(s,rawFields,base,as) {
    if (s.saving) return;
    const fields = normalizeFields(rawFields);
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
        rememberCreator(fields);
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
    const controls = {};
    let idTouched = !!base, assetTouched = !!base;

    function section(title) {
        const box = el("div","pack-section");
        box.append(el("h3","",title));
        const grid = el("div","pack-grid");
        box.append(grid);
        return {box,grid};
    }

    function add(grid,key,label,options,placeholder = "") {
        const input = controls[key] = el(options ? "select" : "input");
        if (options) for (const [value,name] of Object.entries(options)) input.add(new Option(name,value));
        input.id = "pack-"+key;
        input.value = fields[key] ?? "";
        if (placeholder) input.placeholder = placeholder;
        input.oninput = () => {
            fields[key] = input.value;
            if (key === "id") idTouched = true;
            if (key === "asset") assetTouched = true;
            if (key === "en" && !base) {
                const slug = toSlug(input.value);
                if (slug) {
                    if (!idTouched) controls.id.value = fields.id = slug;
                    if (!assetTouched) controls.asset.value = fields.asset = slug;
                }
            }
            update();
        };
        grid.append(field(label,input));
        return input;
    }

    const work = section(t.packSectionWork);
    add(work.grid,"kind",t.packKind,{hat:t.packHat,character:t.packCharacter,wok:t.packWok,spatula:t.packSpatula});
    add(work.grid,"armMode",t.armMode,{"builtin-ik":t.ikArms,"mesh-arms":t.meshArms});
    add(work.grid,"layerSplit",t.layerSplit,{"auto-preview":t.autoSplit,"front-only":t.frontOnly,"back-only":t.backOnly,groups:t.groupSplit});
    add(work.grid,"zh",t.nameZh);
    add(work.grid,"en",t.nameEn,null,t.packNameEnPlaceholder);
    add(work.grid,"descZh",t.descZh,null,t.packDescPlaceholder);
    add(work.grid,"descEn",t.descEn,null,t.packDescPlaceholder);

    const creator = section(t.packSectionCreator);
    add(creator.grid,"author",t.authorName,null,t.packAuthorPlaceholder);
    add(creator.grid,"url",t.authorUrl,null,t.packUrlPlaceholder);

    const licenseSelect = el("select");
    licenseSelect.id = "pack-license-preset";
    for (const [code,labelKey] of licenses) licenseSelect.add(new Option(t[labelKey],code));
    licenseSelect.add(new Option(t.licenseCustom,"__custom__"));

    const licenseCustom = controls.license = el("input");
    licenseCustom.id = "pack-license";
    licenseCustom.placeholder = t.licenseCustomPlaceholder;
    const licenseDesc = el("p","license-note");

    function syncLicense(value) {
        const match = licenses.find(([code]) => code === value);
        if (match) {
            licenseSelect.value = match[0];
            licenseCustom.hidden = true;
            licenseCustom.value = match[0];
            licenseDesc.textContent = t[match[2]];
        } else {
            licenseSelect.value = "__custom__";
            licenseCustom.hidden = false;
            licenseCustom.value = value ?? "";
            licenseDesc.textContent = t.licenseCustomDesc;
        }
    }
    licenseSelect.onchange = () => {
        if (licenseSelect.value === "__custom__") {
            licenseCustom.hidden = false;
            if (licenses.some(([code]) => code === fields.license)) {
                licenseCustom.value = fields.license = "";
            }
            licenseDesc.textContent = t.licenseCustomDesc;
            licenseCustom.focus();
        } else {
            fields.license = licenseSelect.value;
            syncLicense(fields.license);
        }
    };
    licenseCustom.oninput = () => { fields.license = licenseCustom.value; };
    syncLicense(fields.license);

    const licenseField = field(t.packLicense,licenseSelect);
    licenseField.classList.add("span-2");
    licenseField.append(licenseCustom,licenseDesc);
    creator.grid.append(licenseField);

    const ids = section(t.packSectionIds);
    ids.box.classList.add("pack-ids");
    ids.grid.classList.add("three");
    add(ids.grid,"id",t.packId);
    add(ids.grid,"asset",t.assetId);
    add(ids.grid,"version",t.packVersion);

    function update() {
        controls.armMode.parentElement.hidden = fields.kind!=="character";
        controls.layerSplit.parentElement.hidden = fields.kind!=="hat";
    }
    update();

    const attached = el("small","pack-attached",base ? t.packAttached+" · "+base.fields.id+" "+base.fields.version : "");
    attached.hidden = !base;
    const attach = button(t.packAttach,() => {
        const picker = el("input");
        picker.type = "file";picker.accept = ".catplugins";
        picker.onchange = async () => {
            try {
                const archive = await encode(picker.files[0]);
                const {meta} = await api("open",{archive});
                base = {archive,fields:meta};
                idTouched = true;
                for (const [key,value] of Object.entries(meta)) {
                    fields[key] = value;
                    if (key === "license") syncLicense(value);
                    else if (controls[key]) controls[key].value = value;
                }
                attached.textContent = t.packAttached+" · "+meta.id+" "+meta.version;
                attached.hidden = false;
            } catch (error) { report(asError(error,"badPack")); }
        };
        picker.click();
    });
    const submit = button(t.savePack,() => write(s,{...fields},base,as),"save");
    submit.id = "pack-submit";submit.classList.add("primary");
    const footer = row(attach,submit);
    footer.classList.add("pack-footer");
    dialog(t.packSettings,work.box,creator.box,ids.box,attached,footer);
}
