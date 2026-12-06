import assert from "node:assert/strict";
import test from "node:test";
import {readFileSync} from "node:fs";
import {demoAngle, demoDuration, Springs} from "../../services/editor/motion.mjs";
import {parseProject} from "../../services/editor/project.mjs";

const apple = parseProject(readFileSync(new URL("../../arts/plugins/core.catplugins/assets/hat/apple-hood/hat.catmesh",import.meta.url),"utf8"));

test("the editor enforces desktop clipping limits even for shared subtrees", () => {
    const withClips = extra => parseProject(JSON.stringify({...apple,asset:{
        ...apple.asset,clips:[...apple.asset.clips,...extra]
    }}));
    const n = apple.asset.clips.length;
    const chain = [{op:0}];
    for (let i=1;i<16;i++) chain.push({op:3,left:n+i-1,right:n});
    withClips(chain);
    const bad = error => error.code==="badMask";
    assert.throws(() => withClips([...chain,{op:3,left:n+15,right:n}]),bad);
    assert.throws(() => withClips([{op:3,left:n,right:n}]),bad);
    assert.throws(() => withClips(Array(257).fill({op:0})),bad);
    const shared = chain.slice(0,11).map((c,i) => i ? {...c,right:c.left} : c);
    assert.throws(() => withClips(shared),bad);
});

test("the four-second turn and settling interval drive springs at 30, 45 and 60 fps", () => {
    assert.equal(demoDuration,7.5);
    assert.deepEqual(demoAngle(-.01),[0,0]);
    assert.deepEqual(demoAngle(1),[Math.sin(.78),.9*Math.sin(1.11)]);
    assert.deepEqual(demoAngle(4),[0,0]);
    const peaks = [];
    for (const fps of [30,45,60]) {
        const springs = new Springs();
        let peak = 0;
        for (let i = 0; i <= demoDuration*fps; i++) {
            const time = i/fps;
            springs.step(apple,demoAngle(time),1/fps,time,i === 4*fps);
            assert.equal(springs.states.has("stem"),false);
            for (const [id,state] of springs.states) {
                const limit = apple.bones.find(b => b.id === id).physics.maxAngle;
                assert.ok(Math.abs(state.angle) <= limit*1.15+.00001);
            }
            if (time < 4) peak = Math.max(peak,Math.abs(springs.states.get("leaf_3").angle));
        }
        assert.ok(peak > 8,"motion should excite the leaf beyond idle breathing");
        assert.ok(Math.abs(springs.states.get("leaf_3").angle)<4);
        peaks.push(peak);
    }
    assert.ok(Math.max(...peaks)-Math.min(...peaks)<1.5);
});

test("inertia follows world orientation, explicit jumps keep displacement and suppress impulses", () => {
    const project = {bones:[
        {id:"parent",parent:"",position:[0,0],rotation:90},
        {id:"tip",parent:"parent",position:[10,0],rotation:0,physics:{anchored:false,stiffness:90,damping:5,maxAngle:12,drive:1}}
    ]};
    function step(x,jumped) {
        const springs = new Springs();
        springs.step(project,[0,0],0,0);
        springs.step(project,[x,0],1/30,1,jumped);
        return springs;
    }
    const right = step(.16,false), left = step(-.16,false);
    assert.ok(right.states.get("tip").angle>0 && left.states.get("tip").angle<0);
    assert.deepEqual(step(1,true).states,step(0,false).states);
    right.jump();
    assert.ok(right.states.get("tip").angle>0);
    right.step(project,[-1,0],.0000001,1);
    assert.ok(Math.abs(right.states.get("tip").angle)<=13.8);
});

test("the angular limit allows a damped overshoot in either direction", () => {
    const project = {bones:[{id:"b",parent:"",position:[0,0],rotation:90,
        physics:{anchored:false,stiffness:120,damping:1,maxAngle:10,drive:1}}]};
    for (const sign of [-1,1]) {
        const springs = new Springs();
        springs.step(project,[0,0],0,0);
        springs.step(project,[sign*.2,0],1/30,1/30);
        const speed = Math.abs(springs.states.get("b").velocity);
        springs.step(project,[sign*.4,0],1/30,2/30);
        const state = springs.states.get("b");
        assert.ok(sign*state.angle>10 && sign*state.angle<11.5);
        assert.ok(Math.abs(state.velocity)<speed);
    }
});
