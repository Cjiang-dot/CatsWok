import assert from "node:assert/strict";

export async function canvasChecks(page) {
    const result = await page.evaluate(async () => {
        const {newPart} = await import("/mesh.mjs");
        const {frame} = await import("/pose.mjs");
        const {draw} = await import("/render.mjs");
        const {MASK} = await import("/project.mjs");
        const canvas = document.createElement("canvas");
        canvas.width = canvas.height = 128;
        const ctx = canvas.getContext("2d",{willReadFrequently:true});
        const part = newPart("line",4,[32,32],[40,40]);
        part.paths = [{closed:false,points:[[12,32],[52,32]]}];
        part.style.width = .25;
        const project = {parts:[part],bones:[],asset:{vector:true,clips:[]}};
        const paint = pixelRatio => draw(ctx,project,frame(project,[0,0]),{pixelRatio});
        const hits = [];
        for (const dpr of [1,2,3]) {
            ctx.setTransform(dpr,0,0,dpr,0,0);
            const {pick} = paint(dpr);
            hits.push(!!pick(32,34.5,() => true),!!pick(32,36,() => true));
        }
        ctx.resetTransform();
        const a = newPart("left",MASK,[20,32],[12,20]), b = newPart("right",MASK,[44,32],[12,20]);
        project.parts.push(a,b);
        project.asset.clips = [
            {op:1},{op:2,mask:a.id},{op:2,mask:b.id},{op:4,left:1,right:2},{op:3,left:0,right:3}
        ];
        const create = document.createElement.bind(document);
        let count = 0;
        document.createElement = (...args) => {
            if (args[0]==="canvas") count++;
            return create(...args);
        };
        const samples = [], allocations = [];
        try {
            for (const index of [0,4,3,3]) {
                ctx.clearRect(0,0,128,128);
                part.clipSamples.fill(index);
                const {pick} = paint(1);
                samples.push([20,32,44].map(x => [
                    ctx.getImageData(x,32,1,1).data[3]>0,!!pick(x,32,() => true)
                ]));
                allocations.push(count);
            }
        } finally { delete document.createElement; }
        const fill = newPart("gradient",3,[32,32]);
        fill.captured = true;
        fill.paintSamples = Array.from({length:9},() => ({
            kind:2,start:[1.4,.9],end:[1,1],focus:[.9,.9],width:1,stops:[[0,0xffffffff],[1,0xff000000]]
        }));
        project.parts = [fill];
        let nested = false;
        const gradient = ctx.createRadialGradient.bind(ctx);
        ctx.createRadialGradient = (x,y,r,a,b,R) => {
            nested = r>=0 && Math.hypot(x-a,y-b)+r<R;
            return gradient(x,y,r,a,b,R);
        };
        paint(1);
        return {hits,samples,allocations,nested};
    });
    assert.deepEqual(result.hits,[true,false,true,false,true,false]);
    const off = [false,false], on = [true,true];
    assert.deepEqual(result.samples,[[off,off,off],[off,off,off],[on,off,on],[on,off,on]]);
    const [empty,intersection,first,second] = result.allocations;
    assert.ok(empty===0 && intersection===0 && first>0 && first===second);
    assert.ok(result.nested);
    console.log("DPR picking, empty and compound masks, scratch reuse and radial gradient containment passed");
}
