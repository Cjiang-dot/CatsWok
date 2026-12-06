import assert from "node:assert/strict";
import {execFileSync} from "node:child_process";
import {isDeepStrictEqual} from "node:util";
import {rebuild} from "../../services/editor/mesh.mjs";
import {GROUP, validate} from "../../services/editor/project.mjs";

// Executed inside the browser with the same modules served to the editor.
async function compare({index,views,baseline}) {
    const {parseProject,serialize} = await import("/project.mjs");
    const {frame,paths,pose} = await import("/pose.mjs");
    const {Springs,demoAngle,demoDuration} = await import("/motion.mjs");
    const {draw} = await import("/render.mjs");
    const input = parseProject(await (await fetch("/projects/"+index)).text());
    const project = parseProject(serialize(input));
    const canvas = document.createElement("canvas");
    canvas.width = 430;
    canvas.height = 370;
    const ctx = canvas.getContext("2d",{willReadFrequently:true});
    const read = () => ctx.getImageData(0,0,430,370).data;
    const scores = [];
    let deformation = null;
    if (baseline) {
        const reference = parseProject(JSON.stringify(baseline));
        const changed = reference.parts.flatMap((part,i) => part.nodes.length!==project.parts[i].nodes.length ? [i] : []);
        const a = new Springs(), b = new Springs();
        let delta = 0, peakSpring = 0, samples = 0;
        const sample = (angle, animated) => {
            const first = frame(reference,angle,null,0,animated ? a.states : undefined);
            const second = frame(project,angle,null,0,animated ? b.states : undefined);
            for (const i of changed) {
                const p = reference.parts[i], q = project.parts[i];
                const before = paths(p,pose(p,first));
                const after = paths(q,pose(q,second));
                for (const [j,path] of before.entries())
                    for (const [k,[x,y]] of path.points.entries()) {
                        const [xx,yy] = after[j].points[k];
                        delta = Math.max(delta,Math.hypot(x-xx,y-yy));
                    }
            }
            samples++;
        };
        project.monitors.forEach(angle => sample(angle,false));
        const fps = 30;
        for (let i=0; i<=demoDuration*fps; ++i) {
            const time = i/fps, angle = demoAngle(time);
            a.step(reference,angle,1/fps,time,i===4*fps);
            b.step(project,angle,1/fps,time,i===4*fps);
            for (const [id,state] of a.states) {
                const actual = b.states.get(id);
                if (!actual || state.angle!==actual.angle || state.velocity!==actual.velocity)
                    throw Error("Spring state changed");
                peakSpring = Math.max(peakSpring,Math.abs(state.angle));
            }
            sample(angle,true);
        }
        deformation = {samples,delta,peakSpring};
    }
    for (const [i,angle] of project.monitors.entries()) {
        const image = new Image();
        image.src = "data:image/png;base64,"+views[i];
        await image.decode();
        if (image.width!==430 || image.height!==370) throw Error("Reference size");
        ctx.clearRect(0,0,430,370);
        ctx.drawImage(image,0,0);
        const expected = read();
        ctx.fillStyle = "rgb("+expected.slice(0,3).join(",")+")";
        ctx.fillRect(0,0,430,370);
        ctx.save();
        // Align GDI+ integer pixel centers to Canvas half-integer centers for this comparison.
        ctx.translate(.5,.5);
        draw(ctx,project,frame(project,angle));
        ctx.restore();
        const actual = read();
        let error = 0, intersection = 0, union = 0;
        for (let j = 0; j < actual.length; j+=4) {
            let a = 0, b = 0;
            for (let k = 0; k < 3; k++) {
                error += Math.abs(expected[j+k]-actual[j+k]);
                a = Math.max(a,Math.abs(expected[j+k]-expected[k]));
                b = Math.max(b,Math.abs(actual[j+k]-expected[k]));
            }
            if (a>30 || b>30) union++;
            if (a>30 && b>30) intersection++;
        }
        scores.push({name:project.name,view:i,mae:error/(430*370*3),iou:intersection/union});
    }
    return {text:serialize(project),scores,deformation};
}

export async function reference(page,python,root,ref) {
    await page.locator("#sway").uncheck();
    const fixtures = JSON.parse(execFileSync(python,["-B","test/editor/fixtures.py",ref],{
        cwd:root,encoding:"utf8",maxBuffer:64*1024*1024
    }));
    const names = await page.evaluate(() => fetch("/projects").then(r => r.json()));
    assert.equal(fixtures.length,22);
    assert.equal(new Set(fixtures.map(f => f.project.asset.category+"/"+f.project.name)).size,22);
    const all = [];
    let rebuilt = 0;
    for (const {project,views,baseline} of fixtures) {
        const index = names.indexOf(project.asset.category+"/"+project.name);
        assert.ok(index>=0,project.name);
        const result = await page.evaluate(compare,{index,views,baseline});
        assert.ok(isDeepStrictEqual(JSON.parse(result.text),project),project.name+" round trip");
        all.push(...result.scores);
        if (baseline) {
            const {samples,delta,peakSpring} = result.deformation;
            assert.ok(samples>=230 && delta<1e-7,JSON.stringify({name:project.name,samples,delta}));
            if (project.bones.some(b => b.physics && !b.physics.anchored)) assert.ok(peakSpring>1);
            console.log(JSON.stringify({name:project.name, samples, delta, peakSpring}));
        }
        for (const [i,part] of project.parts.entries()) {
            if (part.role===GROUP) continue;
            const copy = structuredClone(part);
            const doc = {...project,animations:structuredClone(project.animations),parts:project.parts.slice()};
            doc.parts[i] = copy;
            rebuild(doc,copy);
            validate(doc);
            assert.ok(copy.contours.length,project.name+" / "+part.name);
            rebuilt++;
        }
    }
    assert.equal(rebuilt,732);
    assert.equal(all.length,198);
    const worst = all.reduce((a,b) => a.mae>b.mae ? a : b);
    const lowest = all.reduce((a,b) => a.iou<b.iou ? a : b);
    console.log(JSON.stringify({projects:fixtures.length,rebuilt,views:all.length,
        mean:all.reduce((s,r) => s+r.mae,0)/all.length,worst,lowest}));
    // Check each view independently. A blank image or displaced silhouette must fail
    // even when most pixels are background. Allow rasterizer and gradient differences.
    for (const result of all)
        assert.ok(result.mae<1.5 && result.iou>.96,JSON.stringify(result));
}
