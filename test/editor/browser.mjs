// Run from the repository with Playwright and the chosen browser installed.
// BROWSER=chromium|firefox|webkit node test/editor/browser.mjs [path/to/REF1]
import assert from "node:assert/strict";
import {spawn} from "node:child_process";
import {once} from "node:events";
import {createRequire} from "node:module";
import {resolve} from "node:path";
import {createInterface} from "node:readline";
import {fileURLToPath} from "node:url";
import {plugins} from "./plugins.mjs";
import {reference} from "./reference.mjs";
import {interactions, mobile} from "./interactions.mjs";
import {canvasChecks} from "./canvas.mjs";
import {localization} from "./language.mjs";

const root = fileURLToPath(new URL("../../",import.meta.url));
const ref = resolve(process.argv[2] ?? resolve(root,"../REF1"));
const python = process.env.PYTHON || (process.platform==="win32" ? "python" : "python3");
const engine = process.env.BROWSER || "chromium";
const playwright = createRequire(import.meta.url)("playwright");
const server = spawn(python,["-B","services/editor/server.py","--port","0"],
    {cwd:root,stdio:["ignore","pipe","pipe"]});
let browser, stderr = "";
server.stderr.on("data",chunk => { stderr = (stderr+chunk).slice(-4096); });
try {
    const lines = createInterface({input:server.stdout});
    const url = await Promise.race([
        once(lines,"line").then(([url]) => url),
        once(server,"exit").then(() => { throw Error(stderr || "Editor failed to start"); })
    ]);
    browser = await playwright[engine].launch({executablePath:process.env[engine.toUpperCase()+"_EXECUTABLE"]});
    console.log(engine,browser.version());
    const page = await browser.newPage({locale:"zh-TW",viewport:{width:1440,height:920},deviceScaleFactor:2});
    const errors = [];
    page.on("pageerror",e => errors.push(e.message));
    page.on("dialog",dialog => dialog.accept());
    page.setDefaultTimeout(10000);
    await page.addInitScript(() => {
        window.showSaveFilePicker = window.showOpenFilePicker = undefined;
        Object.defineProperty(navigator,"languages",{value:["ZH_hAnT_TW"],configurable:true});
    });
    await page.goto(url);
    await page.locator("#layers .selected").waitFor();
    assert.equal(await page.locator("html").getAttribute("lang"),"zh-CN");
    await plugins(page);
    await canvasChecks(page);
    await interactions(page);
    await localization(page);
    await mobile(browser,url);
    await reference(page,python,root,ref);
    assert.deepEqual(errors,[]);
} finally {
    try { await browser?.close(); }
    finally { server.kill(); }
}
