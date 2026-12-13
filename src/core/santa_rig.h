#pragma once
// The santa hat is six SVG layers, not a mesh, so it brings no bones of its own: the droop
// and the pompom used to hang off the head absolutely rigid. This is the short chain that
// gives them the leaf's physics - anchored at the hat's tip, three joints down the droop,
// the last one the pompom's pivot - plus the skinning that swings the drawn vertices with
// it. Joints are in the hat's own coordinates (the SVG already lives in scene space, y down),
// so the numbers move with the art, not with the cat.
#include "catmesh_runtime.h"
#include <algorithm>
#include <cmath>
#include <vector>
namespace santa {
// Hat tip junction, mid droop, pompom pivot.
inline constexpr catmesh::V joints[3] = {{44.5, 3}, {60, 30}, {68, 56}};
// Where along the droop each joint owns the most: root -> tip, 0..1. The tents are narrow
// enough that the hat tip belongs to the root alone and the pompom to the last joint alone.
inline constexpr double centers[3] = {.15, .55, 1.};
inline constexpr double span = .45;
inline const std::vector<catmesh::Bone> &chain() {
    // Physics from the fourth-seven round, already softened to the leaf's gain by
    // Motion::step (these bones are not the tail's, so they take leafGain and the 1.4/.9
    // idle). The drive is deliberately a third of that sketch: at full strength a head snap
    // swung the pompom a fifth of the hat's width, which read as a flag, not a hat.
    static const std::vector<catmesh::Bone> bones = [] {
        const double physics[3][4] = {{120, 12, 28, .3}, {60, 2.8, 14, .18}, {34, 2.2, 24, .28}};
        std::vector<catmesh::Bone> chain(3);
        for (size_t i = 0; i < chain.size(); ++i) {
            const catmesh::V next = i + 1 < chain.size() ? joints[i + 1] : catmesh::V{61.5, 72};
            const catmesh::V along = next - joints[i];
            auto &bone = chain[i];
            bone.parent = int(i) - 1;
            bone.rest.origin = joints[i];
            bone.rest.angle = std::atan2(along.y, along.x);
            bone.local = bone.rest;
            bone.length = along.norm();
            bone.active = true;
            bone.stiffness = physics[i][0];
            bone.damping = physics[i][1];
            bone.limit = physics[i][2];
            bone.drive = physics[i][3];
            // Staggered by chain order, the same way the leaf and the tail are.
            bone.phase = .6 * double(i);
        }
        return chain;
    }();
    return bones;
}
// Share of each joint at a point on the droop: a tent per joint, normalised, so the tail
// root stays put and the pompom rides the last joint alone.
inline void weights(catmesh::V p, double w[3]) {
    const catmesh::V axis = joints[2] - joints[0];
    const double length = axis.x * axis.x + axis.y * axis.y;
    const catmesh::V d = p - joints[0];
    const double u = length > 1e-9 ? std::clamp((d.x * axis.x + d.y * axis.y) / length, 0., 1.) : 0.;
    double sum = 0;
    for (int i = 0; i < 3; ++i) {
        w[i] = std::max(0., 1. - std::abs(u - centers[i]) / span);
        sum += w[i];
    }
    if (sum <= 1e-9) {
        w[0] = w[1] = 0;
        w[2] = 1;
        return;
    }
    for (int i = 0; i < 3; ++i)
        w[i] /= sum;
}
// One vertex, swung by all three joints. Small angles about fixed pivots, so a plain
// weighted sum of the three rotations is enough - no matrix to invert, no drift.
inline catmesh::V apply(catmesh::V p, const catmesh::Motion &motion) {
    double w[3];
    weights(p, w);
    catmesh::V out = p;
    for (size_t i = 0; i < 3 && i < motion.states.size(); ++i) {
        if (w[i] <= 1e-6)
            continue;
        const double a = motion.states[i].angle * catmesh::rad;
        const catmesh::V d = p - joints[i];
        const double c = std::cos(a), s = std::sin(a);
        const catmesh::V swung{joints[i].x + d.x * c - d.y * s, joints[i].y + d.x * s + d.y * c};
        out = out + (swung - p) * w[i];
    }
    return out;
}
} // namespace santa
