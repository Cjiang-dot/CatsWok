import assert from "node:assert/strict";

async function change(field,value) {
    await field.evaluate((node,value) => {
        node.value = value;
        node.dispatchEvent(new Event("change",{bubbles:true}));
    },String(value));
}

async function save(page) {
    const pending = page.waitForEvent("download");
    await page.locator('[data-act="export"]').click();
    await page.locator("#dialogBody button").filter({hasText:".catmesh"}).click();
    const file = await pending;
    assert.match(file.suggestedFilename(),/\.catmesh$/);
    const chunks = [];
    for await (const chunk of await file.createReadStream()) chunks.push(chunk);
    return JSON.parse(Buffer.concat(chunks));
}

async function editorGestures(page) {
    const result = await page.evaluate(async () => {
        const {Stage} = await import("/stage.mjs");
        const {mirrorColumn} = await import("/mesh.mjs");
        const frame = () => new Promise(resolve => requestAnimationFrame(resolve));
        // Observe the running editor without requiring a production debugging API.
        let stage, draws = 0;
        const draw = Stage.prototype.draw;
        Stage.prototype.draw = function() { stage = this; draws++; return draw.call(this); };
        document.querySelector('[data-act="fit"]').click();
        const {s,canvas} = stage;
        const bounds = canvas.getBoundingClientRect();
        const [x,y] = stage.positions[0].map((n,i) =>
            [bounds.left,bounds.top][i]+stage.center[i]+(n-s.project.asset.center[i])*stage.scale);
        const undo = s.past.length;
        const capture = canvas.setPointerCapture;
        // Synthetic events have no OS pointer capture. Real mouse capture is exercised on the timeline.
        canvas.setPointerCapture = () => {};
        const pointer = (type,id,x,y,kind="mouse") => canvas.dispatchEvent(new PointerEvent("pointer"+type,{
            pointerId:id,pointerType:kind,clientX:x,clientY:y,button:0,bubbles:true
        }));
        const wheel = (deltaY,deltaMode,extra={}) => {
            s.fit();
            canvas.dispatchEvent(new WheelEvent("wheel",{deltaY,deltaMode,clientX:x,clientY:y,...extra}));
            return s.zoom;
        };
        try {
            const line = wheel(-1,1), pixel = wheel(-28,0), page = wheel(-1,2), pinch = wheel(-28,0,{ctrlKey:true});
            wheel(-100,0,{altKey:true});
            const radius = s.radius;
            s.soft = false;
            s.fit();
            stage.draw();
            pointer("down",1,x,y);
            const initial = s.part.nodes[0].setup[0], topology = s.part.triangles;
            draws = 0;
            for (let i = 1; i<=25; i++) pointer("move",1,x+i,y);
            const sync = draws;
            await frame();
            const after = draws, reused = s.part.triangles === topology;
            pointer("up",1,x+35,y);
            const dx = (s.part.nodes[0].setup[0]-initial)*stage.scale;
            s.history(false);
            s.mode = "view";
            s.angle = [-1,0];
            s.refresh();
            const [vx,vy] = stage.positions[0].map((n,i) =>
                [bounds.left,bounds.top][i]+stage.center[i]+(n-s.project.asset.center[i])*stage.scale);
            const source = s.part.nodes[0].pose[3][0], scale = stage.scale;
            const baseline = structuredClone(s.part);
            mirrorColumn(baseline,0);
            const otherParts = () => JSON.stringify(s.project.parts.filter(p => p.id !== s.partId));
            const others = otherParts(), beforeClick = s.current;
            pointer("down",1,vx,vy);
            pointer("up",1,vx,vy);
            const clickOnly = s.current === beforeClick;
            s.nodes = new Set(s.part.nodes.map((_,i) => i));
            pointer("down",1,vx,vy);
            pointer("up",1,vx+.25,vy);
            const subtle = (s.part.nodes[0].pose[3][0]-source)*scale;
            document.querySelector('[data-act="mirror"]').click();
            const mirrored = s.part.nodes.some((n,i) => n.pose[5][0] < baseline.nodes[i].pose[5][0]-1e-8);
            const isolated = others === otherParts();
            while (s.past.length > undo) s.history(false);
            s.mode = "base";
            s.angle = [0,0];
            s.refresh();
            pointer("down",1,x,y);
            pointer("move",1,x+35,y);
            await frame();
            pointer("cancel",1,x+40,y);
            const rolledBack = s.part.nodes[0].setup[0]===initial;
            s.nodes.clear();
            pointer("down",2,x-15,y,"touch");
            pointer("up",2,x-15,y,"touch");
            const touchHit = s.nodes.has(0);
            pointer("down",3,bounds.left+stage.center[0]-50,bounds.top+stage.center[1],"touch");
            pointer("down",4,bounds.left+stage.center[0]+50,bounds.top+stage.center[1],"touch");
            const a = bounds.left+stage.center[0], b = bounds.top+stage.center[1];
            pointer("move",3,a-80,b+12,"touch");
            pointer("move",4,a+120,b+12,"touch");
            pointer("up",3,a-80,b+12,"touch");
            pointer("up",4,a+120,b+12,"touch");
            const zoom = s.zoom, pan = s.pan, unchanged = s.past.length===undo;
            s.fit();
            stage.draw();
            draws = 0;
            for (const repeat of [false,true,true]) canvas.dispatchEvent(new KeyboardEvent("keydown",{key:" ",repeat,bubbles:true}));
            const space = [canvas.style.cursor,draws];
            window.dispatchEvent(new KeyboardEvent("keyup",{key:" "}));
            const batches = [];
            const paint = stage.paintPreviews;
            stage.paintPreviews = function() {
                const start = this.nextPreview;
                paint.call(this);
                batches.push(this.nextPreview-start);
            };
            stage.thumbnails();
            for (let i=0; i<10 && stage.previewFrame; i++) await frame();
            stage.paintPreviews = paint;
            // Exercise the real editor tick during an active vertex drag.
            const sway = document.querySelector("#sway");
            sway.click();
            await frame();
            const before = s.springs.last;
            pointer("down",1,x,y);
            const grabbed = stage.drag?.type;
            const frozen = JSON.stringify([...s.springs.states]);
            await frame();
            await frame();
            const paused = !!before && grabbed==="nodes" && frozen===JSON.stringify([...s.springs.states]);
            pointer("cancel",1,x,y);
            const demo = document.querySelector('[data-act="demo"]');
            demo.click();
            await frame();
            const focused = s.zoom>1 && s.started!==null && s.angle.every(Number.isFinite);
            demo.click();
            sway.click();
            document.querySelector('[data-act="fit"]').click();
            return {line,pixel,page,pinch,radius,sync,after,reused,dx,subtle,clickOnly,mirrored,isolated,rolledBack,touchHit,zoom,pan,unchanged,space,batches,paused,focused};
        } finally {
            canvas.setPointerCapture = capture;
            Stage.prototype.draw = draw;
        }
    });
    assert.equal(result.line,result.pixel);
    assert.ok(result.page>result.line && result.pinch>result.line && result.radius>36);
    assert.equal(result.sync,0);
    assert.equal(result.after,1);
    assert.ok(result.reused && Math.abs(result.dx-35)<1,JSON.stringify(result));
    assert.ok(result.clickOnly && Math.abs(result.subtle-.25)<.01 && result.mirrored && result.isolated,JSON.stringify(result));
    assert.ok(result.rolledBack && result.touchHit && result.unchanged,JSON.stringify(result));
    assert.equal(result.zoom,2);
    assert.ok(Math.abs(result.pan[0]-20)<1 && Math.abs(result.pan[1]-12)<1);
    assert.deepEqual(result.space,["grab",0]);
    assert.deepEqual(result.batches,[2,2,2,2,1]);
    assert.ok(result.paused && result.focused,JSON.stringify(result));
    console.log("Gestures, frame batching, topology identity, cancellation and thumbnail budget passed");
}

async function drag(page,x,y,dx,dy) {
    await page.mouse.move(x,y);
    await page.mouse.down();
    await page.mouse.move(x+dx,y+dy,{steps:6});
    await page.mouse.up();
}

async function rig(page) {
    await page.locator('[data-tab="rig"]').click();
    const [x,y] = await page.evaluate(async () => {
        const project = await (await fetch("/projects/0")).json();
        const p = project.bones[0].position;
        const canvas = document.getElementById("canvas"), rect = canvas.getBoundingClientRect();
        const m = canvas.getContext("2d").getTransform();
        return [rect.left+(p[0]*m.a+m.e)/devicePixelRatio,rect.top+(p[1]*m.d+m.f)/devicePixelRatio];
    });
    const field = page.locator('#rig input[type="number"]').first();
    const before = +await field.inputValue();
    await drag(page,x,y,24,8);
    assert.ok(+await field.inputValue()>before);
    await page.locator('[data-act="undo"]').click();
    assert.equal(+await field.inputValue(),before);
    console.log("Canvas bone manipulation and undo passed");
}

async function timeline(page) {
    const q = selector => page.locator(selector);
    const close = () => q('[data-act="close"]').click();
    await q('[data-mode="animation"]').click();
    await page.getByRole("button",{name:"新建动画",exact:true}).click();
    const add = q("#timeline .track").first().locator("button").last();
    await add.click();
    await q("#scrub").evaluate(n => {
        n.value = 1;
        n.dispatchEvent(new Event("input"));
        n.dispatchEvent(new Event("change"));
    });
    await add.click();
    const rail = q("#timeline .rail").first(), keys = rail.locator("button");
    assert.equal(await keys.count(),2);
    await keys.last().click();
    const fields = q("#dialogBody input"), error = q("#dialogError");
    await change(fields.first(),0);
    assert.match(await error.textContent(),/已有关键帧/);
    await change(fields.first(),1.25);
    assert.equal(await error.textContent(),"");
    await q("#dialogBody select").selectOption("2");
    await change(fields.nth(1),.44);
    assert.equal(await fields.nth(3).getAttribute("min"),"0.44");
    await change(fields.nth(3),.2);
    assert.equal(await fields.nth(3).inputValue(),"0.75");
    await close();
    const bounds = await rail.boundingBox(), key = await keys.last().boundingBox();
    const x = key.x+key.width/2;
    await drag(page,x,key.y+key.height/2,bounds.x+bounds.width*.75-x,0);
    assert.equal(await q("#dialog").isVisible(),false);
    await q("#timeline .row").first().locator("button").last().click();
    // Let a non-integer FPS reach project validation to exercise rollback within the same dialog.
    await fields.nth(2).evaluate(n => n.step="any");
    await change(fields.nth(2),29.5);
    assert.match(await error.textContent(),/帧率/);
    await change(fields.first(),"Recovered clip");
    await close();
    const clip = (await save(page)).animations.at(-1);
    assert.equal(clip.name,"Recovered clip");
    assert.equal(clip.fps,30);
    assert.equal(clip.views.length,2);
    assert.ok(Math.abs(clip.views[1].time-1.5)<=1/30);
    assert.deepEqual(clip.views[1].curve.c1,[.44,.1]);
    console.log("Key collision, clip validation rollback, Bézier bounds, real key dragging and download passed");
}

async function recovery(page) {
    const q = selector => page.locator(selector);
    await q('[data-mode="base"]').click();
    await q("#fill").evaluate(n => {
        n.value = "#12abcd";
        n.dispatchEvent(new Event("input"));
    });
    assert.equal((await q("#fillHex").inputValue()).toLowerCase(),"#12abcd");
    await q("#fill").dispatchEvent("change");
    await change(q("#width"),65);
    await change(q("#alpha"),-1);
    assert.equal(+await q("#width").inputValue(),40);
    assert.equal(+await q("#alpha").inputValue(),0);
    await change(q("#partName"),"Recovered layer");
    assert.ok(await q("#dirty").textContent());
    await page.reload();
    await q(".draft button").first().click();
    assert.ok(await q("#dirty").textContent());
    const doc = await save(page);
    const style = doc.parts.find(p => p.name==="Recovered layer").style;
    assert.equal(style.fill,0x12abcd);
    assert.equal(style.width,40);
    assert.equal(style.alpha,0);
    await page.reload();
    await q("#layers .selected").waitFor();
    assert.equal(await q("#dialog").isVisible(),false);
    console.log("Live color, numeric limits, IndexedDB restoration and cleanup after save passed");
}

export async function interactions(page) {
    await page.locator("#sway").uncheck();
    await editorGestures(page);
    await rig(page);
    await timeline(page);
    await recovery(page);
}

export async function mobile(browser,url) {
    const page = await browser.newPage({locale:"en-US",viewport:{width:390,height:844},hasTouch:true});
    const errors = [];
    page.on("pageerror",e => errors.push(e.message));
    await page.addInitScript(() => {
        Object.defineProperty(crypto,"randomUUID",{value:undefined});
        window.structuredClone = undefined;
        window.ResizeObserver = undefined;
    });
    await page.goto(url);
    await page.locator("#layers .selected").waitFor({state:"attached"});
    assert.equal(await page.locator("html").getAttribute("lang"),"en-US");
    for (const panel of ["right","center","left"]) {
        await page.locator("#mobile [data-panel="+panel+"]").tap();
        assert.ok(await page.evaluate(() => document.documentElement.scrollWidth<=390 &&
            document.querySelector("main").scrollWidth<=390));
        if (panel==="right") await page.waitForFunction(() => {
            const canvas = document.querySelector("#views button:last-child canvas");
            return canvas.width===Math.round(canvas.getBoundingClientRect().width*devicePixelRatio);
        });
    }
    await page.locator('[data-act="duplicate"]').tap();
    const id = await page.locator("#layers .selected").getAttribute("data-id");
    assert.match(id,/^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$/);
    await page.locator('[data-act="undo"]').tap();
    assert.deepEqual(errors,[]);
    await page.close();
    console.log("Mobile panels, touch controls, English and browser API fallbacks passed");
}
