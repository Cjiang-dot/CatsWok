#pragma once
#include <algorithm>
#include <cmath>

namespace kitchen {
// Animation springs and face projection adapted from KuroCat v1.3.3,
// windows/src/CatPhysics.hpp and windows/src/CatRenderer.hpp.

struct PoseSpring {
    float value = 0, velocity = 0;
    void step(float target, float dt, float stiffness, float damping) {
        const float force = (target - value) * stiffness;
        velocity += (force - velocity * damping) * dt;
        value += velocity * dt;
    }
};

struct CatPose {
    enum class IdleAction {none,pokeLeft,pokeRight,inspectWok,inspectSpatula};
    static constexpr double sleepAfter=90;
    PoseSpring yaw, pitch, roll, eyesX, eyesY, hunt, squash, nod, ear, lean;
    // The ears are attached to the skull, so what moves them is the head, never a key press.
    // `earSway` is the base of the ear trailing the head's own turn: a signed angle that
    // lags a swivel and settles. `earTip` is the upper segment of the same ear, softer and
    // slower, so the tip arrives a few frames after the base and eases past it - the layered
    // delay that makes a real ear look soft. `ear` is left for the idle scratch only.
    PoseSpring earSway, earTip;
    PoseSpring leftReach, rightReach;
    // Mesh cats read these instead of yaw and pitch. The same aim drives a stiffer,
    // slightly underdamped pair, so a mesh head starts turning sooner and settles with
    // a small overshoot. The vector cat redraws its outline every frame and keeps the
    // original springs; a mesh only blends stored views, so it needs the extra push to
    // read as equally lively.
    PoseSpring fastYaw, fastPitch;
    float aimX = 0, aimY = 0, speed = 0, excitement = 0;
    float huntTarget = 0, tailPhase = 0, closure = 0, sleepy = 0;
    float ingredientSide = 0;
    double lastKey = -100, lastMove = -100, blinkStart = -100, nextBlink = 3.2;
    double leftPour = -100, rightPour = -100;
    IdleAction idleAction=IdleAction::none;
    bool idleAllowed=true;
    unsigned idleSides=3,idleSequence=0;
    double idleStart=-100,nextIdle=8;
    float idleWeight=0,idleTap=0;
    // Zero while the cat is awake, one once a butterfly has settled on its crown. It fades in
    // slower than it fades out, because flying down and turning side-on takes longer than
    // startling away.
    float butterfly=0;

    void idleStep(double now,double activity,bool airborne){
        const double quiet=std::max(0.0,now-activity);
        idleWeight=idleTap=0;
        if(quiet<6 || airborne || !idleAllowed){
            idleAction=IdleAction::none;nextIdle=(quiet<6?activity:now)+8;return;
        }
        const float duration=idleAction==IdleAction::inspectWok?3.3f:2.8f;
        if(idleAction!=IdleAction::none && now-idleStart>=duration)idleAction=IdleAction::none;
        if(idleAction==IdleAction::none && now>=nextIdle && quiet<sleepAfter-5){
            constexpr IdleAction sequence[]={IdleAction::pokeLeft,IdleAction::inspectWok,IdleAction::inspectSpatula,IdleAction::pokeRight};
            idleAction=sequence[idleSequence++%4];
            if((idleAction==IdleAction::pokeLeft && !(idleSides&1)) ||
               (idleAction==IdleAction::pokeRight && !(idleSides&2)))idleAction=IdleAction::inspectWok;
            idleStart=now;nextIdle=now+11.5+2.4*std::sin(idleSequence*2.3);
        }
        if(idleAction==IdleAction::none)return;
        const float age=float(now-idleStart),span=idleAction==IdleAction::inspectWok?3.3f:2.8f;
        auto ease=[](float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);};
        idleWeight=ease(age/.55f)*ease((span-age)/.65f);
        for(float at:{.95f,1.55f}){
            const float t=(age-at)/.30f;
            if(t>0 && t<1)idleTap+=std::sin(t*3.14159265f)*idleWeight;
        }
    }

    void lookAt(float dx, float dy) {
        float x = dx / 290.f, y = dy / 260.f;
        float norm = std::max(1.f, std::hypot(x,y));
        aimX = x/norm;
        aimY = y/norm;
    }

    void key(double now, bool fromLeft) {
        ingredientSide = fromLeft ? -1.f : 1.f;
        (fromLeft ? leftPour : rightPour) = now;
        lastKey = now;
        excitement = std::min(1.f, excitement+.22f);
        squash.velocity = std::max(-2.5f, squash.velocity-1.3f);
        // No ear kick from a press. A key feeds the cat; the head turns to the box afterwards,
        // and that turn is what carries the ears. Feeding straight into the ears made every tap
        // a separate twitch with no relation to where the cat was looking.
        roll.velocity += ingredientSide*.6f;
    }

    void catchFood() {
        nod.velocity += 48.f;
        squash.velocity -= .8f;
    }

    void step(float dt, double now, double activity, float foodX, float foodZ, bool airborne) {
        idleStep(now,activity,airborne);
        const float boost = std::clamp((speed-460.f)/1100.f,0.f,1.f);
        huntTarget = std::clamp(huntTarget+dt*(speed>460 ? .45f+boost*1.15f : -.65f),0.f,1.f);
        hunt.step(huntTarget,dt,85,16);
        const float h = std::clamp(hunt.value,0.f,1.f);
        float x=aimX, y=aimY;
        if (now-lastKey < .42) {
            float weight = now-lastMove < .25 ? .40f : .85f;
            x += (ingredientSide*.7f-x)*weight;
            y += (.86f-y)*weight;
        }
        if (airborne) {
            x=std::clamp(foodX/64.f,-1.f,1.f);
            y=std::clamp(1.f-foodZ/90.f,-.8f,1.f);
        }
        if(idleWeight>0){
            float glanceX=0,glanceY=.64f;
            if(idleAction==IdleAction::pokeLeft)glanceX=-.72f;
            if(idleAction==IdleAction::pokeRight)glanceX=.72f;
            if(idleAction==IdleAction::inspectSpatula){glanceX=.43f;glanceY=.48f;}
            if(idleAction==IdleAction::inspectWok)glanceX=.15f*std::sin(float(now-idleStart)*2.1f);
            x+=(glanceX-x)*idleWeight;y+=(glanceY-y)*idleWeight;
        }
        float idle = std::clamp(float((now-activity-sleepAfter)/18),0.f,1.f);
        sleepy += (idle-sleepy)*std::min(1.f,dt*(idle>sleepy?2.f:12.f));
        // The butterfly only dares land once the cat is fully asleep and has stayed that way,
        // and it leaves the moment the player does anything, so it doubles as a sleep cue.
        const bool resting=sleepy>.97f && now-activity>sleepAfter+21 && idleAllowed && !airborne;
        butterfly=std::clamp(butterfly+dt*(resting?1.f/3.f:-1.f/.55f),0.f,1.f);
        x *= 1.f-sleepy;
        y += (.45f-y)*sleepy;
        yaw.step(x,dt,88.f+h*75.f,14.5f+h*4.5f);
        pitch.step(y,dt,88.f+h*75.f,14.5f+h*4.5f);
        fastYaw.step(x,dt,140.f+h*80.f,17.f+h*2.f);
        fastPitch.step(y,dt,140.f+h*80.f,17.f+h*2.f);
        eyesX.step(x*.88f,dt,210.f+h*80.f,21);
        eyesY.step(y*.85f,dt,210.f+h*80.f,21);
        roll.step(yaw.value*(.11f+h*.05f)-yaw.value*pitch.value*.04f,dt,130,16);
        lean.step(yaw.value*4.f,dt,140,18);
        squash.step(-h*.11f,dt,280,18);
        nod.step(h*10.5f+sleepy*5.f,dt,180,19);
        const float curiousEar=(idleAction==IdleAction::pokeLeft?-1.f:1.f)*idleTap*.08f;
        // A soft, heavy leaf rather than a flicked switch. Much less stiff than the rest of the
        // body and damped to zeta ~.35, so one press starts the tip moving slowly, carries it
        // past centre and lets it swing back three shrinking times over about a second and a
        // half. Stiffer or better damped and the ear reads as a twitch instead of as weight.
        ear.step(curiousEar,dt,150,8.6f);
        // Physics, not a trigger. The base of the ear is dragged by the head's own angular
        // speed: it leans while the head is turning and swings back as the head arrives, damped
        // to zeta ~.66 so it overshoots at most once. `tanh` is the soft ceiling - a flick and a
        // violent flick both settle near .105 rad rather than folding the ear over, which is
        // what the unbounded gain used to do. Small pointer drifts stay under a couple of
        // pixels; a full turn towards a box is what actually swings them.
        const float turn=-fastYaw.velocity;
        earSway.step(std::tanh(turn*.70f)*.15f,dt,230,20);
        // The upper segment trails the base through its own soft spring: about seventy
        // milliseconds behind, zeta ~.50 so it eases past and returns. A steady turn leaves the
        // two at the same angle; what it adds is the moment a turn starts and the moment it
        // stops, where the tip keeps going for a few frames after the base has turned. That
        // delay is the whole of the "soft".
        earTip.step(earSway.value,dt,90,9);
        leftReach.step(now-leftPour<.105 ? 1.f : 0.f,dt,1050,47);
        rightReach.step(now-rightPour<.105 ? 1.f : 0.f,dt,1050,47);

        excitement *= std::exp(-dt*3.4f);
        tailPhase = std::fmod(tailPhase + dt*(1.85f+excitement*2.4f+h*2.8f-sleepy*1.1f),6283.1853f);
        if (now>=nextBlink && h<.35f && sleepy<.5f) {
            blinkStart=now;
            nextBlink=now+4.1+std::sin(now*2.27)*1.3;
        }
        float t=float((now-blinkStart)/.14);
        closure=std::max(sleepy*.96f,(t>=0 && t<1)?std::sin(t*3.14159265f):0.f);
    }
};
}
