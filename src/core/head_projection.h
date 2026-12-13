#pragma once
#include "wok_motion.h"

namespace kitchen {
inline constexpr float faceX = 191, eyeY = Motion::eyeLine;

template<class Point>
struct HeadProjection {
    const kitchen::CatPose& pose;
    bool heavy, straining;
    float yaw, cy, sy, cp, sp, cr, sr, dx, dy;
    // The clock the mesh ear rig reads for its slow idle drift. The vector cat never asks:
    // its ears already swing on the pose's own spring inside rim().
    double now;
    explicit HeadProjection(const Motion& m) : pose(m.cat),heavy(m.isHeavy()),straining(m.straining()),yaw(pose.yaw.value*.64f),
        cy(std::cos(yaw)), sy(std::sin(yaw)), cp(std::cos(pose.pitch.value*.38f)),
        sp(std::sin(pose.pitch.value*.38f)), cr(std::cos(pose.roll.value*.68f)),
        sr(std::sin(pose.roll.value*.68f)), dx(pose.lean.value+pose.yaw.value*5.f),
        dy(pose.nod.value+pose.pitch.value*4.8f+float(std::sin(m.now*2.1))*1.6f
           -m.bracePulse()*(5.f+3.f*float(std::sin((m.now-m.lastEffort)*64)))), now(m.now) {}

    Point place(float x,float y) const {
        return {faceX+dx+x*cr-y*sr, eyeY+dy+x*sr+y*cr+y*pose.squash.value*.12f};
    }

    Point project(float x,float y,float z) const {
        return place(x*cy+z*sy,(y-eyeY)*cp+(z*cy-x*sy)*sp);
    }

    Point surface(float x,float y) const {
        const float u=x/82.f, v=(y-eyeY)/62.f;
        const float z=58.f*std::sqrt(std::max(0.f,1-u*u-v*v));
        return project(x,y,z);
    }

    Point rim(float x,float y) const {
        return rim(x,y,std::clamp((100.f-y)/61.f,0.f,1.f));
    }
    Point rim(float x,float y,float earWeight) const {
        const float u=x-faceX, v=y-eyeY;
        // Projected half-extent of an ellipsoid, including the side that
        // rolls into view. Orthographic rotation of a flat card loses this term.
        const float cheekX=u*std::hypot(cy,72.f/82.f*sy);
        // As the muzzle tips down its rounded underside becomes the outline.
        // Give the lower eye rings and whisker roots room above that tangent.
        float jaw=std::clamp((y-124.f)/36.f,0.f,1.f);
        const float cheekY=v*std::hypot(cp,58.f/62.f*sp)+22.f*std::max(0.f,sp)*jaw;
        earWeight=earWeight*earWeight*(3.f-2.f*earWeight);
        const float earX=u*cy-17.f*sy;
        const float earY=v*cp+(-17.f*cy-u*sy)*sp+u*sy*.10f
                        +pose.ear.value*(u/75.f)*24.f;
        return place(cheekX+(earX-cheekX)*earWeight,cheekY+(earY-cheekY)*earWeight);
    }

};

}
