import assert from "node:assert/strict";

export async function plugins(page) {
    const q = selector => page.locator(selector);
    const click = name => q('[data-act="'+name+'"]').click();
    const take = async action => {
        const pending = page.waitForEvent("download");
        await action();
        const file = await pending;
        assert.match(file.suggestedFilename(),/\.catplugins$/);
        const chunks = [];
        for await (const chunk of await file.createReadStream()) chunks.push(chunk);
        return Buffer.concat(chunks);
    };
    await click("save");
    await q("#pack-author").fill("Example Artist");
    await q("#pack-url").fill("javascript:bad");
    // Use the dialog's actual button to exercise localized native validation.
    await q("#pack-submit").click();
    await page.waitForFunction(() => document.querySelector("#dialogError").textContent.includes("https://"));
    await q("#pack-url").fill("https://example.org/art");
    await q("#pack-id").fill("wardrobe");
    const first = await take(() => q("#pack-submit").click());
    const open = buffer => q("#file").setInputFiles({name:"wardrobe.catplugins",mimeType:"application/octet-stream",buffer});
    await Promise.all([page.waitForResponse(r => r.url().endsWith("/plugin/open") && r.request().postData().includes('"selected"')),open(first)]);
    await page.waitForFunction(() => document.querySelector("#library").value==="local");
    await q("#partName").fill("Test layer");
    await q("#partName").press("Tab");
    const patch = await take(() => click("save"));
    assert.match(await q("#status").innerText(),/1\.0\.1/);
    await click("saveAs");
    await q("#pack-asset").fill("second");
    const minor = await take(() => q("#pack-submit").click());
    assert.match(await q("#status").innerText(),/1\.1\.0/);
    await open(minor);
    await q("#dialogBody button").first().waitFor();
    assert.equal(await q("#dialogBody button").count(),2);
    await q("#dialogBody button").first().click();
    await q("#dialog").waitFor({state:"hidden"});
    assert.equal(await q("#partName").inputValue(),"Test layer");
    assert.ok(patch.length>100);
    await page.reload();
    await q("#layers .selected").waitFor();
    console.log("Compressed save, native validation, localized errors, reopening and version bumps passed");
}
