import assert from "node:assert/strict";
import test from "node:test";
import {edges, edgeId, grid, turn} from "../../services/editor/geometry.mjs";
import {angleKey, layerState} from "../../services/editor/pose.mjs";
import {fitGroup, groupParts, insertNode, newPart, rebuild, removeNodes, swapBaseLayers} from "../../services/editor/mesh.mjs";
import {blankClip} from "../../services/editor/project.mjs";

const layer = (center = [0,0]) => newPart("layer",3,center,[20,20]);
const doc = (...parts) => ({parts,asset:{center:[0,0]},bones:[],animations:[]});

function checkEdges(p) {
    const sides = new Set(p.triangles.flatMap(edges).map(e => edgeId(...e)));
    for (const edge of [...p.constraints,...p.contours.flatMap(edges)]) assert.ok(sides.has(edgeId(...edge)));
    for (const f of p.triangles) assert.ok(Math.abs(turn(...f.map(i => p.nodes[i].rest)))>=1e-5);
}

test("base ordering swaps slots and preserves existing keyed visibility and offsets", () => {
    const a = layer(), b = layer(), project = doc(a,b);
    swapBaseLayers(project,a,b);
    assert.deepEqual(project.parts,[b,a]);
    assert.equal(a.angleKeys.length+b.angleKeys.length,0);
    for (const angle of grid) {
        Object.assign(angleKey(a,angle),{hasOrder:true,order:8,hasVisible:true,visible:false});
        Object.assign(angleKey(b,angle),{hasOrder:true,order:4});
    }
    a.angleKeys[0].offsets[0] = [3,4];
    swapBaseLayers(project,a,b);
    for (const angle of grid) {
        assert.deepEqual(layerState(a,0,angle),{visible:false,order:4});
        assert.deepEqual(layerState(b,1,angle),{visible:true,order:8});
    }
    assert.deepEqual(a.angleKeys[0].offsets[0],[3,4]);
    assert.equal(a.angleKeys.length,9);
    assert.equal(b.angleKeys.length,9);
});

test("inserting on a contour splits its constraint and interpolates rig, pose and animation", () => {
    const p = layer(), project = doc(p), clip = blankClip("motion");
    p.contours = [[0,1,2,3]];
    p.constraints = [[1,0]];
    p.boneWeights = p.nodes.map((_,i) => [{bone:i ? "b" : "a",weight:1}]);
    const key = angleKey(p,[.2,.1]);
    key.offsets[1] = [4,8];
    clip.deforms = [{part:p.id,keys:[{time:0,offsets:structuredClone(key.offsets)}]}];
    project.animations.push(clip);
    const i = insertNode(project,p,p.nodes.map(n => n.rest),[0,-10]);
    assert.ok(p.nodes[i].corner);
    assert.deepEqual(p.contours,[[0,i,1,2,3]]);
    assert.deepEqual(p.constraints,[[1,i],[i,0]]);
    assert.deepEqual(key.offsets[i],[2,4]);
    assert.deepEqual(clip.deforms[0].keys[0].offsets[i],[2,4]);
    assert.deepEqual(p.boneWeights[i].map(w => w.weight),[.5,.5]);
    assert.throws(() => removeNodes(project,p,new Set([i])));
    checkEdges(p);
    rebuild(project,p);
    assert.ok(p.nodes.some(n => n.corner && n.rest[0]===0 && n.rest[1]===-10));
    checkEdges(p);
});

test("rebuild splits crossing contours, keeps islands separate and handles short strokes", () => {
    const p = layer(), project = doc(p);
    p.paths = [
        {closed:true,points:[[-9,-9],[0,9],[-9,9],[0,-9]]},
        {closed:true,points:[[2,-9],[9,-9],[9,9],[2,9]]}
    ];
    rebuild(project,p);
    assert.equal(p.contours.length,3);
    for (const f of p.triangles) assert.equal(new Set(f.map(i => p.nodes[i].rest[0]>1)).size,1);
    checkEdges(p);
    const line = layer();
    line.paths = [{closed:false,points:[[0,0],[.1,.05],[.2,.11]]}];
    rebuild(doc(line),line);
    assert.ok(line.triangles.length);
    checkEdges(line);
});

test("refitting a group includes new members and keeps keyed state and track lengths", () => {
    const p = layer(), project = doc(p);
    const g = groupParts(project,[p],"group");
    angleKey(g,[0,0]).hasVisible = true;
    const clip = blankClip("move");
    clip.deforms = [{part:g.id,keys:[{time:0,offsets:g.nodes.map(() => [1,2])}]}];
    project.animations.push(clip);
    const added = layer([80,70]);
    added.parent = g.id;
    project.parts.push(added);
    fitGroup(project,g.id);
    assert.ok(g.nodes.some(n => n.rest[0]>=90 && n.rest[1]>=80));
    assert.ok(g.angleKeys[0].hasVisible);
    assert.equal(clip.deforms[0].keys[0].offsets.length,g.nodes.length);
});
