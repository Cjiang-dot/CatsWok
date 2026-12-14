#pragma once
// The SVG droop hangs from a short chain in hat coordinates (y down).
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
// Reference depth at the shared tip of the crown and hanging fold.
inline constexpr double bodyZ = 2;
inline constexpr catmesh::V pompomCenter{63, 72};

// The crown widens towards the band. The fold starts on this surface and
// curves around the side towards the front, taking the pompom with it.
inline double crownDepth(catmesh::V p) {
    const double height = std::sqrt(std::clamp((p.y - joints[0].y) / 50., 0., 1.));
    const double center = joints[0].x + (2. - joints[0].x) * height;
    const double width = 6. + 41. * height;
    const double u = (p.x - center) / width;
    return bodyZ + 27. * height * std::max(0., 1. - u * u);
}
inline double foldDepth(catmesh::V p) {
    const double wrap = catmesh::smooth((p.y - joints[0].y) / (pompomCenter.y - joints[0].y));
    return crownDepth(p) * (1. - wrap) + (bodyZ + 25.) * wrap;
}
// Depth of the white fur band. It is the one part with a surface of its own: a ring around
// the crown, so its middle is the part nearest the viewer and its two ends curve away, and
// its lower rim stands in front of its upper one. On a single plane it was a stripe of paper
// that neither gained width on the near side nor slid behind the cone on the far side.
inline double brimDepth(double x, double y) {
    const double u = (x - 1.) / 47.;
    const double ring = std::sqrt(std::max(0., 1. - u * u));
    const double lean = std::clamp((y - 58.) / 25., -1., 1.);
    return bodyZ + 14. * ring + 4. * lean;
}
inline const std::vector<catmesh::Bone> &chain() {
    // The solver's hat branch shares the leaf's speed gain but drops its 1.4/.9 idle:
    // a hat droops from its tip and only lags a moving head, then settles back to the
    // drawn shape. The drive stays soft so a head snap swings the pompom a fraction of
    // the hat's width, like cloth, not a flag.
    static const std::vector<catmesh::Bone> bones = [] {
        const double physics[3][4] = {{114, 14, 15, .36}, {78, 12, 14, .30}, {60, 10, 13, .23}};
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
            bone.hat = true;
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
// One vertex, swung by all three joints. The joints are a chain, so each one turns inside
// the frame the one above it left behind: a point riding the pompom inherits the droop's
// travel instead of pivoting in place. Skinning the chain about three fixed pivots was why
// the droop could swing eight pixels while the pompom, welded to the last joint, moved two.
inline catmesh::V apply(catmesh::V p, const catmesh::Motion &motion, bool pompom = false) {
    double w[3];
    weights(pompom ? pompomCenter : p, w);
    const std::vector<catmesh::Bone> &bones = chain();
    catmesh::Transform world[3];
    for (int i = 0; i < 3; ++i) {
        const auto &b = bones[size_t(i)];
        const double swing = i < int(motion.states.size()) ? motion.states[size_t(i)].angle * catmesh::rad : 0.;
        if (i == 0) {
            world[0] = {b.rest.origin, b.rest.angle + swing};
            continue;
        }
        // Where this joint sits in the parent's own frame, so composing the two turns keeps
        // the rest chain exactly where it was drawn.
        const auto &parent = bones[size_t(i - 1)];
        const catmesh::V offset = b.rest.origin - parent.rest.origin;
        const double c = std::cos(-parent.rest.angle), s = std::sin(-parent.rest.angle);
        const catmesh::V local{offset.x * c - offset.y * s, offset.x * s + offset.y * c};
        world[i] = world[i - 1].child({local, b.rest.angle - parent.rest.angle + swing});
    }
    catmesh::V out{};
    for (int i = 0; i < 3; ++i) {
        if (w[i] <= 1e-6)
            continue;
        const auto &b = bones[size_t(i)];
        const catmesh::V moved =
            world[i].origin + catmesh::Transform{{}, world[i].angle - b.rest.angle}.rotate(p - b.rest.origin);
        out = out + moved * w[i];
    }
    return out;
}
} // namespace santa
