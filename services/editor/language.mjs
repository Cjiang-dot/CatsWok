import {tables} from "./messages.mjs";

const locales = Object.keys(tables);
const cookie = "catswok_editor_locale";
const normalize = tag => tag.replace(/_/g,"-").toLowerCase();

function systemLocale() {
    const preferences = navigator.languages?.length ? navigator.languages : [navigator.language || "en-US"];
    for (const tag of preferences) {
        const wanted = normalize(tag);
        const exact = locales.find(key => normalize(key) === wanted);
        if (exact) return exact;
        const nearby = locales.find(key => normalize(key).split("-")[0] === wanted.split("-")[0]);
        if (nearby) return nearby;
    }
    return "en-US";
}

function savedChoice() {
    try {
        const pair = document.cookie.split(/;\s*/).find(value => value.startsWith(cookie+"="));
        return pair?.slice(cookie.length+1);
    } catch { return "auto"; }
}

export let preference, t, errors;
export function useLanguage(choice,save = false) {
    preference = locales.includes(choice) ? choice : "auto";
    const locale = preference === "auto" ? systemLocale() : preference;
    ({labels:t,errors} = tables[locale]);
    document.documentElement.lang = locale;
    if (save) {
        try {
            const age = preference === "auto" ? 0 : 31536000;
            document.cookie = cookie+"="+preference+"; Max-Age="+age+"; Path=/; SameSite=Strict";
        } catch { /* The selection still applies to this page when cookies are disabled. */ }
    }
}

useLanguage(savedChoice());
