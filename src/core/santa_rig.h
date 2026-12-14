#pragma once
// The SVG droop hangs from a short chain in hat coordinates (y down).
#include "catmesh_runtime.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
namespace santa {
// Follow the centre of the red cloth from its fixed junction to the pompom.
inline constexpr std::array<catmesh::V, 6> joints{{
    {44.5, 3}, {49, 14}, {54, 25}, {59, 36}, {64, 47}, {66, 59}
}};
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
        const double physics[joints.size()][4] = {
            {132, 16, 8, .21}, {117, 15, 8, .18}, {101, 13, 8, .16},
            {86, 12, 8, .14}, {71, 11, 8, .12}, {58, 10, 8, .11}
        };
        std::vector<catmesh::Bone> chain(joints.size());
        for (size_t i = 0; i < chain.size(); ++i) {
            const catmesh::V next = i + 1 < chain.size() ? joints[i + 1] : pompomCenter;
            const catmesh::V along = next - joints[i];
            auto &bone = chain[i];
            bone.parent = int(i) - 1;
            bone.rest.origin = joints[i];
            bone.rest.angle = std::atan2(along.y, along.x);
            bone.local = bone.rest;
            if (i != 0) {
                const auto &parent = chain[i - 1].rest;
                bone.local = {catmesh::Transform{{}, -parent.angle}.rotate(joints[i] - parent.origin),
                              bone.rest.angle - parent.angle};
            }
            bone.length = along.norm();
            bone.active = true;
            bone.hat = true;
            bone.stiffness = physics[i][0];
            bone.damping = physics[i][1];
            bone.limit = physics[i][2];
            bone.drive = physics[i][3];
        }
        return chain;
    }();
    return bones;
}
class DroopPose {
    std::array<catmesh::Transform, joints.size()> transforms;

  public:
    explicit DroopPose(const catmesh::Motion &motion) {
        const auto &bones = chain();
        catmesh::Transform world;
        for (size_t i = 0; i < joints.size(); ++i) {
            auto local = bones[i].local;
            if (i < motion.states.size())
                local.angle += motion.states[i].angle * catmesh::rad;
            world = world.child(local);
            transforms[i] = {world.origin, world.angle - bones[i].rest.angle};
        }
    }

    catmesh::V apply(catmesh::V p, bool pompom = false) const {
        const auto at = [&](size_t i) { return transforms[i].origin + transforms[i].rotate(p - joints[i]); };
        if (pompom || p.y >= joints.back().y)
            return at(joints.size() - 1);
        for (size_t i = 1; i < joints.size(); ++i) {
            if (p.y <= joints[i].y) {
                const double weight = catmesh::smooth((p.y - joints[i-1].y) / (joints[i].y - joints[i-1].y));
                return at(i-1) * (1. - weight) + at(i) * weight;
            }
        }
        return p;
    }
};
} // namespace santa
