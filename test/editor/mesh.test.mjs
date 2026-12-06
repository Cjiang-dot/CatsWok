import assert from "node:assert/strict";
import test from "node:test";
import {deformation, dragProject, influence, moveNodes, newPart} from "../../services/editor/mesh.mjs";
import {angleKey, frame, paths, pose, residual} from "../../services/editor/pose.mjs";
import {blankClip} from "../../services/editor/project.mjs";

const part = () => newPart("test",3,[0,0],[20,20]);

test("single-pivot transforms use horizontal motion and bounded scaling", () => {
    const p = part(), points = p.nodes.map(n => n.rest);
    const weights = [.5,.5,.5,.5,1];
    const run = (dx,tool) => deformation(p,points,weights,[0,0],[dx,1],tool);
    const scale = run(1,"scale");
    assert.ok(Math.abs(scale[0][0]+5*(Math.exp(.025)-1))<1e-8);
    assert.deepEqual(run(500,"scale")[0],[-20,-20]);
    assert.deepEqual(run(-500,"scale")[0],[4.5,4.5]);
    const rotation = run(1,"rotate");
    assert.ok(rotation[0][0]>0 && rotation[0][1]<0);
    assert.deepEqual(rotation[4],[0,0]);
});

test("soft selection follows mesh edges and stays on connected islands", () => {
    const p = {triangles:[[0,1,2],[3,4,5],[2,1,6]]};
    const points = [[0,0],[9,0],[8,1],[.1,0],[.2,.1],[0,.2],[0,1]];
    const weights = influence(p,points,new Set([0]),12);
    assert.equal(weights[0],1);
    assert.ok(weights[2]>0 && weights[2]<1);
    assert.deepEqual(weights.slice(3),[0,0,0,0]);
    assert.equal(influence(p,points,new Set([0,3]),12)[3],1);
});

test("mirror pairs use rest space after an asymmetric head turn", () => {
    const p = part();
    p.mirror = true;
    const posed = [[-4,4],[7,8],[9,16],[-7,20],[2,9]];
    const d = deformation(p,posed,[1,0,0,0,0],posed[0],[1,6],"move");
    assert.deepEqual(d[1],[-5,2]);
});

test("drag previews share topology and preserve the drag origin across all editing modes", () => {
    const p = part(), clip = blankClip("test");
    const project = {parts:[p],bones:[],animations:[clip]};
    const angle = [.25,.3], change = p.nodes.map(() => [3,4]);
    angleKey(p,angle);
    const original = JSON.stringify(project);
    for (const mode of ["base","view","animation"]) {
        const next = dragProject(project,p.id,mode,clip.id), copy = next.parts[0];
        const view = frame(next,angle,mode === "animation" ? next.animations[0] : null);
        moveNodes(next,copy,view,mode,change);
        assert.equal(copy.triangles,p.triangles);
        assert.equal(copy.paths,p.paths);
        const moved = paths(copy,pose(copy,view))[0].points[0];
        assert.deepEqual(moved,[-7,-6]);
        assert.equal(JSON.stringify(project),original);
    }
});

test("continuous angle interpolation updates after moving or adding a key", () => {
    const p = part(), key = angleKey(p,[.5,.5]);
    key.offsets[0] = [10,0];
    assert.ok(residual(p,[.25,.25])[0][0]>0);
    key.angle = [-.5,-.5];
    assert.equal(residual(p,[.25,.25])[0][0],0);
    angleKey(p,[.3,.3]).offsets[0] = [3,0];
    assert.ok(residual(p,[.25,.25])[0][0]>0);
});
