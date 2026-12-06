import {newId} from "./project.mjs";

// Keep one recovery copy per open document. A restored copy gets its own ID so
// two tabs editing the same file never overwrite each other's next change.
export class Drafts {
    constructor(warn) {
        this.warn = warn;
    }

    async open() {
        try {
            this.db = await new Promise((resolve,reject) => {
                const request = indexedDB.open("CatsWokEditor",1);
                request.onupgradeneeded = () => request.result.createObjectStore("drafts",{keyPath:"id"});
                request.onsuccess = () => resolve(request.result);
                request.onerror = request.onblocked = reject;
            });
            this.db.onversionchange = () => this.db.close();
            const entries = await new Promise((resolve,reject) => {
                const request = this.db.transaction("drafts").objectStore("drafts").getAll();
                request.onsuccess = () => resolve(request.result);
                request.onerror = reject;
            });
            return entries.sort((a,b) => b.updated-a.updated);
        } catch {
            this.db = null;
            return [];
        }
    }

    write(change) {
        try {
            const tx = this.db.transaction("drafts","readwrite");
            tx.onabort = () => this.warn(tx.error);
            change(tx.objectStore("drafts"));
        } catch (error) {
            this.warn(error);
        }
    }

    remove(id) {
        this.write(store => store.delete(id));
    }

    resume(draft) { this.source = draft; }

    sync(s) {
        if (!s.dirty) {
            if (this.last) this.remove(this.last.id);
            this.last = null;
            return;
        }
        if (this.last?.text === s.current && this.last.title === s.title) return;
        const source = this.source;
        this.source = null;
        const next = {id:this.last?.id ?? newId(),text:s.current,title:s.title,updated:Date.now()};
        this.last = next;
        this.write(store => {
            store.put(next);
            if (source) {
                // Retire the copy we just opened only if it hasn't changed in another tab.
                const previous = store.get(source.id);
                previous.onsuccess = () => {
                    if (previous.result?.text === source.text) store.delete(source.id);
                };
            }
        });
    }
}
