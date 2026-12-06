import assert from "node:assert/strict";

export async function localization(page) {
    const q = selector => page.locator(selector);
    const language = q("#language"), status = q("#status"), name = q("#partName");
    const choose = value => language.selectOption(value);
    const invalid = text => q("#file").setInputFiles({
        name:"invalid.catmesh",mimeType:"application/octet-stream",buffer:Buffer.from(text)
    });
    const httpError = () => page.evaluate(async () => {
        const response = await fetch("/missing");
        return [response.status,response.headers.get("Content-Language"),await response.text()];
    });
    assert.equal(await language.inputValue(),"auto");
    const original = await name.inputValue();
    await name.fill("My layer");
    await name.blur();
    await q('[data-view="2"]').click();
    await invalid("{");
    await page.waitForFunction(() => document.getElementById("status").textContent.includes("无法解析"));
    await choose("en-US");
    assert.equal(await q("html").getAttribute("lang"),"en-US");
    assert.match(await status.textContent(),/valid JSON/);
    assert.equal(await name.inputValue(),"My layer");
    assert.equal(+await q("#x").inputValue(),1);
    assert.ok(await q("#dirty").textContent());
    assert.equal(await q('[data-view="4"]').innerText(),"Front");
    assert.equal(await q('[data-act="undo"]').getAttribute("aria-label"),"Undo");
    assert.equal(await q("#search").getAttribute("placeholder"),"Find a layer");
    assert.equal(await q('[data-act="save"] svg').count(),1);
    assert.deepEqual(await httpError(),[404,"en-US","The requested project or editor resource was not found."]);

    await q('[data-act="undo"]').click();
    assert.equal(await name.inputValue(),original.replace(/^图形 /,"Shape "));
    assert.equal(await q("#dirty").textContent(),"");
    await page.reload();
    await q("#layers .selected").waitFor();
    assert.equal(await language.inputValue(),"en-US");
    await q('[data-act="help"]').click();
    assert.match(await q("#dialogBody").innerText(),/Undo/);
    await q('[data-act="close"]').click();
    await q('[data-act="options"]').click();
    await q('#dialogBody input[type="number"]').first().evaluate(node => {
        node.value = -1;
        node.dispatchEvent(new Event("change"));
    });
    assert.match(await q("#dialogError").textContent(),/number from 1 to 999/);
    await q('[data-act="close"]').click();
    const broken = await page.evaluate(async () => {
        const p = await (await fetch("/projects/0")).json();
        p.parts[0].name = "Leaf {1}";
        p.parts[0].triangles = [[0,0,0]];
        return JSON.stringify(p);
    });
    await invalid(broken);
    await page.waitForFunction(() => document.getElementById("status").textContent.includes("triangle"));
    assert.match(await status.textContent(),/Leaf \{1\}/);
    await choose("zh-CN");
    assert.match(await status.textContent(),/三角网格/);
    assert.equal(await q('[data-view="4"]').innerText(),"正面平视");
    assert.deepEqual(await httpError(),[404,"zh-CN","找不到请求的工程或编辑器资源。"]);
    await page.evaluate(() => {
        window.showSaveFilePicker = async () => { throw new DOMException("raw permission detail","NotAllowedError"); };
    });
    await q('[data-act="save"]').click();
    await q("#pack-submit").click();
    await page.waitForFunction(() => document.getElementById("dialogError").textContent.includes("权限"));
    assert.doesNotMatch(await q("#dialogError").textContent(),/raw permission/);
    await q('[data-act="close"]').click();
    await choose("en-US");
    await q('[data-act="save"]').click();
    await q("#pack-submit").click();
    await page.waitForFunction(() => document.getElementById("dialogError").textContent.includes("permissions"));
    await q('[data-act="close"]').click();
    await page.evaluate(async () => {
        window.showSaveFilePicker = undefined;
        const {report} = await import("/ui.mjs");
        report(new TypeError("untranslated internal details"));
    });
    assert.match(await status.textContent(),/Something went wrong/);
    await choose("auto");
    assert.match(await status.textContent(),/意外错误/);
    assert.doesNotMatch(await status.textContent(),/untranslated/);
    await page.reload();
    await q("#layers .selected").waitFor();
    assert.equal(await language.inputValue(),"auto");
    assert.equal(await q("html").getAttribute("lang"),"zh-CN");
    await page.evaluate(() => {
        Object.defineProperty(navigator,"languages",{value:["fr-CA"],configurable:true});
        window.dispatchEvent(new Event("languagechange"));
    });
    assert.equal(await q("html").getAttribute("lang"),"en-US");
    await page.reload();
    await q("#layers .selected").waitFor();
    console.log("Language persistence, live error translation, HTTP errors, undo and system fallback passed");
}
