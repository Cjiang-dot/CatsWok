import {t, errors} from "./language.mjs";
import {EditorError, errorText} from "./errors.mjs";

const paths = {
    box:"M3 8V3h5m8 0h5v5m0 8v5h-5m-8 0H3v-5M12 3h.1M21 12h.1M12 21h.1M3 12h.1",
    undo:"M9 5 4 10l5 5M4 10h10a6 6 0 0 1 0 12h-2",
    redo:"m15 5 5 5-5 5m5-5H10a6 6 0 0 0 0 12h2",
    file:"M5 3h9l5 5v13H5zM14 3v6h5M9 13h6m-6 4h4",
    folder:"M3 7V4h7l2 3h8v3M2 10h20l-3 10H4z",
    save:"M4 3h13l4 4v14H3V3zM7 3v6h9V3M7 21v-8h10v8",
    export:"M12 15V3M7 8l5-5 5 5M4 14v6h16v-6",
    copy:"M8 8h12v13H8zM4 16H3V3h12v1",
    layers:"m12 3 10 5-10 5L2 8zM2 12l10 5 10-5M2 16l10 5 10-5",
    group:"M3 3h5v5H3zM16 16h5v5h-5zM11 5h8v8M5 11v8h8",
    ungroup:"M3 3h6v6H3zM15 15h6v6h-6zM15 3v6h6M9 21v-6H3",
    plus:"M5 12h14M12 5v14", minus:"M5 12h14", close:"M5 5l14 14M19 5 5 19",
    search:"M17 10a7 7 0 1 1-14 0 7 7 0 0 1 14 0zm-2 5 6 6",
    up:"M12 20V4M5 11l7-7 7 7", down:"M12 4v16m-7-7 7 7 7-7",
    trash:"M3 6h18M9 6V3h6v3M6 6l1 15h10l1-15M10 10v7m4-7v7",
    sliders:"M3 7h4m5 0h9M3 17h9m5 0h4M7 5h5v4H7zM12 15h5v4h-5z",
    mesh:"M3 4h18v16H3zM3 4l9 8 9-8m-18 16 9-8 9 8M12 4v16",
    cursor:"M5 3 20 12l-7 1 4 7-3 1-4-7-5 5z",
    rotate:"M4 11a8 8 0 1 1 2 7M4 4v7h7",
    scale:"M4 4h6v6H4zM14 14h6v6h-6zM10 10l4 4M15 4h5v5M20 4l-6 6",
    point:"M5 16 14 7M3 15h5v5H3zM14 4h5v5h-5zM17 13v8m-4-4h8",
    minusPoint:"M5 16 14 7M3 15h5v5H3zM14 4h5v5h-5zM13 17h8",
    connect:"M3 4h5v5H3zM16 15h5v5h-5zM8 9l8 6",
    hand:"M6 12V6a1.5 1.5 0 0 1 3 0v5-7a1.5 1.5 0 0 1 3 0v7-6a1.5 1.5 0 0 1 3 0v7-4a1.5 1.5 0 0 1 3 0v8q0 6-6 6H9q-2 0-4-3l-3-5q0-3 3-1l2 2",
    fit:"M3 9V3h6m6 0h6v6m0 6v6h-6m-6 0H3v-6", grid:"M3 3h18v18H3zM9 3v18M15 3v18M3 9h18M3 15h18",
    play:"m7 4 13 8-13 8z", pause:"M8 5v14M16 5v14",
    mirror:"M12 2v3m0 4v6m0 4v3M8 4 2 19h6zm8 0 6 15h-6z",
    target:"M20 12a8 8 0 1 1-16 0 8 8 0 0 1 16 0zM12 1v6m0 10v6M1 12h6m10 0h6",
    reset:"M3 10a9 9 0 1 1 2 8M3 4v6h6", wave:"M2 12h3l3-8 5 16 3-10 2 2h4",
    eye:"M2 12q10-15 20 0-10 15-20 0zM15 12a3 3 0 1 1-6 0 3 3 0 0 1 6 0z",
    hidden:"M3 3l18 18M2 12q3-5 5-5m4-2q7-1 11 7l-3 4m-3 2Q8 22 2 12",
    lock:"M5 10h14v11H5zM8 10V7a4 4 0 0 1 8 0v3m-4 5v2",
    unlocked:"M5 10h14v11H5zM8 10V7a4 4 0 0 1 8 0m-4 8v2",
    right:"m9 5 7 7-7 7", expanded:"m5 9 7 7 7-7",
    keyboard:"M2 5h20v14H2zM5 9h1m3 0h1m3 0h1m3 0h1M5 12h1m3 0h1m3 0h1m3 0h1M8 15h8",
    bone:"m4 16 12-12 5-1-1 5L8 20l-5 1zM7 14l3 3",
    settings:"M12 15.5a3.5 3.5 0 1 0 0-7 3.5 3.5 0 0 0 0 7zm7.4-2.5.1-1-.1-1 2.1-1.6-2-3.4-2.5 1-1.7-1-.4-2.6h-4l-.4 2.6-1.7 1-2.5-1-2 3.4 2.1 1.6-.1 1 .1 1-2.1 1.6 2 3.4 2.5-1 1.7 1 .4 2.6h4l.4-2.6 1.7-1 2.5 1 2-3.4z",
    soft:"M12 12m-2.5 0a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0-5 0M12 12m-6.5 0a6.5 6.5 0 1 0 13 0a6.5 6.5 0 1 0-13 0M12 2v1.5M12 20.5V22M2 12h1.5M20.5 12H22"
};

export const $ = id => document.getElementById(id);
export const all = selector => [...document.querySelectorAll(selector)];
export function el(tag, className = "", text = "") {
    const node = document.createElement(tag);
    node.className = className;
    node.textContent = text;
    return node;
}
export function icon(key) {
    const svg = document.createElementNS("http://www.w3.org/2000/svg","svg");
    svg.setAttribute("viewBox","0 0 24 24");
    svg.setAttribute("fill","none");
    svg.setAttribute("stroke","currentColor");
    svg.setAttribute("stroke-width","1.75");
    svg.setAttribute("stroke-linejoin","round");
    svg.setAttribute("stroke-linecap","round");
    svg.setAttribute("aria-hidden","true");
    const path = document.createElementNS(svg.namespaceURI,"path");
    path.setAttribute("d",paths[key]);
    svg.append(path);
    return svg;
}
export function tip(node, text) {
    node.title = text;
    node.setAttribute("aria-label",text);
}
export function button(label, action, glyph = "", compact = false) {
    const node = el("button","",compact ? "" : label);
    node.type = "button";
    if (glyph) node.prepend(icon(glyph));
    tip(node,label);
    node.onclick = event => {
        try { Promise.resolve(action(event)).catch(report); }
        catch (e) { report(e); }
    };
    return node;
}
export function row(...children) {
    const node = el("div","row");
    node.append(...children);
    return node;
}
export function field(title, input) {
    const node = el("label",input.type === "checkbox" ? "check" : "field");
    if (input.type === "checkbox") node.append(input,el("span","",title));
    else node.append(el("span","",title),input);
    return node;
}
export function input(value, change, min, max, step = "any") {
    const node = el("input");
    if (typeof value === "boolean") {
        node.type = "checkbox";
        node.checked = value;
    } else {
        if (typeof value === "number") Object.assign(node,{type:"number",min,max,step});
        node.value = value;
    }
    node.onchange = () => {
        if (!node.validity.valid || node.type === "number" && !node.value) {
            const error = numberError(node);
            node.value = value;
            report(error);
            return;
        }
        const next = node.type === "checkbox" ? node.checked : node.type === "number" ? node.valueAsNumber : node.value;
        try {
            change(next);
            value = next;
            if ($("dialog").open) $("dialogError").textContent = "";
        } catch (e) {
            if (node.type === "checkbox") node.checked = value;
            else node.value = value;
            report(e);
        }
    };
    return node;
}
export function select(options, value, change) {
    const node = el("select");
    for (const [id,label] of options) node.add(new Option(label,id));
    node.value = value;
    node.onchange = () => {
        try { change(node.value); }
        catch (e) { report(e); }
    };
    return node;
}
export function dialog(title, ...children) {
    $("dialogTitle").textContent = title;
    $("dialogBody").replaceChildren(...children);
    $("dialogError").textContent = "";
    if (!$("dialog").open) $("dialog").showModal();
}
let currentStatus = () => "";
export function status(key) {
    currentStatus = typeof key === "function" ? key : () => t[key];
    $("status").classList.remove("error");
    $("status").textContent = currentStatus();
}
function numberError(node) {
    if (node.validity.rangeUnderflow || node.validity.rangeOverflow)
        return new EditorError("numberRange",node.min,node.max);
    if (node.validity.stepMismatch && node.step === "1") return new EditorError("wholeNumber");
    return new EditorError("badNumber");
}
export function report(error) {
    if (error?.name === "AbortError") return;
    const message = () => errorText(errors,error);
    if ($("dialog").open) $("dialogError").textContent = message();
    else {
        status(message);
        $("status").classList.add("error");
    }
}
export function localize() {
    for (const n of all("[data-label]")) n.replaceChildren(...n.children,t[n.dataset.label]);
    for (const n of all("[data-tip]")) tip(n,t[n.dataset.tip]);
    for (const n of all("[data-placeholder]")) n.placeholder = t[n.dataset.placeholder];
    $("status").textContent = currentStatus();
}
export function initialize() {
    // Show localized feedback in the same place as project validation errors.
    document.addEventListener("invalid",event => {
        event.preventDefault();
        report(numberError(event.target));
    },true);
    document.title = "CatsWok · " + t.studio;
    for (const n of all("[data-icon]")) n.prepend(icon(n.dataset.icon));
    localize();
}
