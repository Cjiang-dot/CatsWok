#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <random>
#include "cat_pose.h"
#include "food_catalog.h"
#include "catmesh_runtime.h"
#include "santa_rig.h"

namespace kitchen {
struct Vec {
    float x = 0, y = 0;
    Vec operator+(Vec b) const { return {x+b.x, y+b.y}; }
    Vec operator-(Vec b) const { return {x-b.x, y-b.y}; }
    Vec operator*(float k) const { return {x*k, y*k}; }
    float dot(Vec b) const { return x*b.x + y*b.y; }
    float length() const { return std::hypot(x,y); }
    Vec limited(float limit) const {
        float n = length();
        return n > limit ? *this * (limit/n) : *this;
    }
};

inline constexpr int grainCount=208;
inline int sprinklePieces(int id){return (ingredient(id).scallion || isPowder(id) || ingredient(id).fine)?3:(isWet(id)?2:1);}
inline bool stacks(int id){return !isWet(id) && !isPowder(id);}

// The camera fits 52 rows even at the lower (takeaway box) position. Retain
// their order plus one partial row; the quantity itself is never truncated.
struct ToppingPile {
    static constexpr int perRow=12, rows=52, capacity=(rows+1)*perRow;
    std::array<int,capacity> kinds{};
    long long count=0;
    void add(int kind){
        for(int i=0;i<sprinklePieces(kind);++i)kinds[count++%capacity]=static_cast<int>(kind);
    }
    int kind(long long i) const{return kinds[i%capacity];}
    void restore(const PortionBag& amounts){
        // Saves keep ingredient totals. Reconstruct the visible rows directly,
        // even for a pot left waiting through many thousands of keystrokes.
        count=0;
        for(int k=0;k<ingredientCount();++k)if(stacks(k))
            count+=static_cast<long long>(amounts[k])*sprinklePieces(k);
        long long end=0;
        for(int k=0;k<ingredientCount();++k)if(stacks(k)){
            long long start=end;
            end+=static_cast<long long>(amounts[k])*sprinklePieces(k);
            for(long long i=std::max(start,count-capacity);i<end;++i)kinds[i%capacity]=static_cast<int>(k);
        }
    }
};
inline long long bottomRow(long long count,int rows){
    return std::max(0LL,(count-1)/ToppingPile::perRow+1-rows);
}

struct PileSpot {kitchen::Vec offset; float taper;};
inline PileSpot toppingSpot(long long i,long long bottom,long long count,
                            float smallWidth,float baseWidth,float halfDepth){
    const long long first=bottom*ToppingPile::perRow;
    const long long last=std::max(count-1,i);
    const float depth=float(std::max(0LL,last-first))/ToppingPile::perRow;
    const float u=std::clamp(float(i-first)/std::max(1.f,float(last-first)),0.f,1.f);
    // A triangular cross-section holds more pieces near its foot. Put the
    // same number of pieces into a wider foot and progressively thinner rows.
    const float fill=std::clamp((depth-1.f)/5.f,0.f,1.f);
    const float slope=1.f-std::sqrt(1.f-u);
    const float taper=1.f-.96f*fill*slope;
    const float height=depth*6.5f*(u+fill*(slope-u));
    const float width=(smallWidth+(baseWidth-smallWidth)*fill)*taper;
    const int slot=int(i%ToppingPile::perRow);
    const float radius=std::sqrt(((slot*7)%ToppingPile::perRow+.6f)/ToppingPile::perRow);
    const float angle=slot*2.39996f+float((i/ToppingPile::perRow)%127)*1.81f;
    const float x=radius*std::cos(angle);
    return {{width*x,halfDepth*taper*(radius*std::sin(angle)-.50f*(1-x*x))-height},taper};
}

struct Sprinkle {
    double start = -100;
    int variety = 0;
    long long firstPiece=0;
    bool landed=true, forBox=false;
};

enum class GrainPhase { resting, climbing, airborne, settling, spilling, gone };
struct FlightView {
    Vec pan{};
    float angle=0,depth=40.f/81.f,up=std::sqrt(1-depth*depth);
};

// Both rice and toppings use world coordinates on the horizontal bowl plane,
// plus z for height. Only their appearance and occupied volume differ.
struct Grain {
    Vec home{},restOffset{},pos{},velocity{},lift{},lip{},releaseDrift{};
    float layer=0,restLayer=0,variation=0,azimuth=0,spin=0,angle=0;
    float z=0,vz=0,liftZ=0,clock=0,climbTime=0,opacity=1,volume=.75f;
    Vec bedOffset{},towerOffset{},riceAnchor{};
    bool deposited=false,fresh=true,flatTower=false;
    FlightView flightView;
    GrainPhase phase=GrainPhase::resting;
};
struct FoodPiece {long long id=-1;Grain grain;};
inline constexpr Vec servingCenter{190,335};
inline constexpr float kitchenIso=.57735027f;
inline constexpr float kitchenUp=.81649658f;
struct WokPose {
    Vec center;
    float angle=0;
};
struct BowlPoint {Vec offset;float height;};

struct Motion {
    std::array<catmesh::Motion,4> springs;
    std::array<plugins::Handle,4> springOwners{plugins::invalid,plugins::invalid,plugins::invalid,plugins::invalid};
    Vec previousPan{},previousVelocity{};
    bool trackingPan=false;
    void animateMeshes(const std::array<plugins::Handle,4>& slots,float dt){
        if(dt<=0)return;
        Vec velocity=(pan-previousPan)*(1.f/std::max(dt,.004f));
        auto acceleration=trackingPan?((velocity-previousVelocity)*(.001f/std::max(dt,.004f))).limited(4):Vec{};
        previousPan=pan;previousVelocity=trackingPan?velocity:Vec{};trackingPan=true;
        for(int i=0;i<4;++i){
            if(springOwners[i]!=slots[i]){springs[i]={};springOwners[i]=slots[i];}
            if(slots[i]==plugins::invalid)continue;
            const auto& entry=plugins::content()[slots[i]];
            const std::vector<catmesh::Bone>*chain=entry.mesh?&entry.mesh->bones:nullptr;
            catmesh::V view{cat.fastYaw.value,cat.fastPitch.value};
            // The santa hat is drawn as an SVG, but its droop and pompom still swing on a
            // chain. Those joints live with the art, so they are stepped here like any other
            // hat's bones and the renderer skins the drawn layers with the result.
            if(!chain&&entry.kind==plugins::Kind::hat&&entry.style==plugins::Style::santa){
                chain=&santa::chain();
                if(slots[0]==plugins::invalid || !plugins::content()[slots[0]].mesh)
                    view={cat.yaw.value,cat.pitch.value};
            }
            if(!chain)continue;
            // The tail chain reads the pose's own phase, so it keeps the rhythm the vector
            // cat had: slower when sleepy, faster while the wok is banged, wider when hunting.
            springs[i].tail=cat.tailPhase;
            if(entry.kind==plugins::Kind::character) springs[i].turnTail(cat.fastYaw.value,dt);
            springs[i].tailSwing=std::min(1.f,cat.hunt.value+cat.excitement*.6f);
            springs[i].step(*chain,view,dt,now,{acceleration.x,acceleration.y});
        }
    }
    CatPose cat;
    double now=0,activity=0,lastBox=-100,lastEffort=-100;
    Vec pan{},panTarget{},food{};
    float z=0,heavyWorked=0,heavyTarget=0;
    float heavyEfficiency=1;
    bool heavyAllowed=true;
    int heavyCapacity=0;
    // Which pan tier the capacity belongs to. Judging by the capacity number broke once the
    // starter pan stopped holding 48 portions, so the tier is carried explicitly.
    int heavyTier=0;
    unsigned tossSerial=0;
    bool mouseTossEnabled=true;
    bool keyTossEnabled=false;
    bool slowFastGesture=true;
    double lastAroma=-100,lastFull=-100;
    // When each skin was folded, and when the pot's main ingredient last landed. Both are
    // shape changes, so both get the same squash-and-spring the served box uses.
    static constexpr int foldedSlots = 10;
    std::array<double,foldedSlots> foldedAt;
    double stapleAt=-100;
    // When the dish that just left the wok dropped into the soup pot.
    double potLandedAt=-100;
    int aromaFlash=0;
    bool completedHeavy=false;
    // Scene-space reference for heavy wok height, independent of the animated head.
    static constexpr float eyeLine=121;
    std::array<Sprinkle,32> rain{};
    std::array<Grain,grainCount> grains{};
    std::array<FoodPiece,ToppingPile::capacity> pieces{};
    unsigned pours=0;
    PortionBag visible{};
    ToppingPile toppings,boxedToppings,soupToppings;
    long long landedPieces=0,mixedPieces=0;
    int handTray[2]={0,0},scoopKind=0;
    std::vector<double> landedAt=std::vector<double>(ingredientCount(),-100);
    // Visual state follows the tray, including between servings.
    std::vector<std::uint32_t> trayArrangements=std::vector<std::uint32_t>(ingredientCount());
    double scoopStart=-100;

    Motion() : Motion(std::random_device{}()) {}
    explicit Motion(std::minstd_rand::result_type seed) : pileRandom(seed) {
        foldedAt.fill(-100);
        for(unsigned i=0;i<grains.size();++i){
            auto& g=grains[i];
            float r=std::sqrt((i+.5f)/grains.size()),a=i*2.399963f;
            g.variation=((i*43+17)%103)/103.f;g.azimuth=a;
            g.home={std::cos(a)*r*35,std::sin(a)*r*23};
            g.angle=range(-3.14f,3.14f);
        }
        shapeRicePile({});
        for(auto& g:grains)placeAtRest(g);
    }

    Vec tilt() const {return pan*.022f;}
    float rimHeight() const {return 40.f-pan.y*.65f;}
    static float tossLaunchSpeed(const Grain& grain){
        return 820.f+120.f*grain.variation-std::min(800.f,grain.layer*4.2f);
    }
    float cameraDepth() const {return rimHeight()/81.f;}
    float cameraUp() const {return std::sqrt(1-cameraDepth()*cameraDepth());}
    FlightView currentView() const {return {pan,-tilt().x*.61086524f,cameraDepth(),cameraUp()};}
    float surface(Vec world) const {
        Vec r=world-pan;
        // The same paraboloid reaches the drawn lip at radius 81 in every direction.
        return 38.f/cameraUp()*r.dot(r)/(81.f*81.f);
    }
    WokPose wokPose() const {
        return {{190+pan.x,218+pan.y*kitchenIso},-tilt().x*.61086524f};
    }
    Vec project(const Grain& g) const {
        const bool flying=g.phase==GrainPhase::airborne || g.phase==GrainPhase::spilling;
        const auto view=flying?g.flightView:currentView();
        Vec r=g.pos-view.pan;
        float y=38+r.y*view.depth-g.z*view.up;
        if(heavyPile && !tossing && !g.flatTower &&
           (g.phase==GrainPhase::resting || g.phase==GrainPhase::settling)){
            r.x=g.riceAnchor.x;
            y=g.riceAnchor.y*rimHeight()/riceAnchorRim;
        }
        if(heavyPile && g.flatTower && !flying){
            const Vec bend=ribbonOffset(std::max(0.f,g.layer-heavyBaseHeight));
            r.x+=bend.x;y+=bend.y*view.up;
        }
        // Food touching the bowl shares its transform. Airborne food retains
        // the view at takeoff while the player moves the receiving bowl.
        WokPose pose{{190+view.pan.x,218+view.pan.y*kitchenIso},view.angle};
        if(!flying)pose=wokPose();
        float c=std::cos(pose.angle),s=std::sin(pose.angle);
        return {pose.center.x+c*r.x-s*y,pose.center.y+s*r.x+c*y};
    }
    float depth(const Grain& g) const {
        const bool flying=g.phase==GrainPhase::airborne || g.phase==GrainPhase::spilling;
        const auto view=flying?g.flightView:currentView();
        return (g.pos.y-view.pan.y)*view.up+g.z*view.depth+view.pan.y*kitchenUp;
    }
    float pileTop() const {
        float top=240;
        for(auto i=firstPiece();i<landedPieces;++i){
            const auto* g=toppingParticle(i);
            if(!g || g->opacity<=0 || (g->phase!=GrainPhase::resting && g->phase!=GrainPhase::settling))continue;
            top=std::min(top,240+(project(*g).y-218)*.92f);
        }
        return top;
    }
    struct HeavyProfile {float thresholdScale,extraSeconds;};
    HeavyProfile heavyProfile() const {
        if(heavyTier==1)return {.68f,1.13f};
        if(heavyTier==2)return {.45f,2.63f};
        return {heavyTier==3?1.20f:1.f,0.f};
    }
    void updateHeavyPile(){
        if(!heavyAllowed)return;
        const float scale=heavyProfile().thresholdScale;
        const float threshold=240-(240-eyeLine)*scale;
        const bool loaded=heavyCapacity>0 && landedPieces>=heavyCapacity*scale;
        if(!tossing && !heavyPile && (pileTop()<threshold || loaded)){heavyPile=true;anchorTower();}
    }
    float heavySeconds() const {
        const float geometric=(1+2*std::clamp((eyeLine-pileTop())/80.f,0.f,1.f))*5.f/3.f;
        if(!heavyCapacity)return geometric;
        const auto profile=heavyProfile();
        const float start=profile.thresholdScale;
        if(start>=1.f)return geometric;
        const float fullness=std::clamp((float(landedPieces)/heavyCapacity-start)/(1-start),0.f,1.f);
        return std::max(geometric,5.f/3.f+fullness*profile.extraSeconds);
    }
    bool isHeavy() const {return heavyPile;}
    bool heavyQualified() const {return heavyPile;}
    bool awaitingHeavyToss() const {return heavyReady && !tossing && !completedHeavy;}
    bool finishingHeavyToss() const {return heavyFinalToss;}
    bool straining() const {return heavyTarget>0 && now-lastHeavyMove<.20;}
    Vec ribbonOffset(float height) const {
        const float at=std::clamp(height/ribbonHeight,0.f,1.f)*(ribbonCount-1);
        const int i=std::min(ribbonCount-2,int(at));const float t=at-i;
        const Vec p=ribbonSpine[i]*(1-t)+ribbonSpine[i+1]*t;
        return {60.f*std::tanh(p.x/60.f),std::min(height,ribbonHeight)-p.y};
    }
    float drawingAngle(const Grain& g) const {
        if(!heavyPile || !g.flatTower)return g.angle;
        const float at=std::clamp((g.layer-heavyBaseHeight)/ribbonHeight,0.f,1.f)*(ribbonCount-1);
        const int i=std::min(ribbonCount-2,int(at));const float t=at-i;
        return g.angle+(ribbon[i].displayAngle*(1-t)+ribbon[i+1].displayAngle*t)*.35f;
    }
    float bracePulse() const {
        float t=float(now-lastEffort)/.32f;
        return t>=0 && t<1?std::sin(t*3.14159f):0;
    }
    const Grain* toppingParticle(long long i) const {
        const auto& p=pieces[i%ToppingPile::capacity];
        return p.id==i?&p.grain:nullptr;
    }
    Vec toppingPosition(long long i,long long) const {
        if(auto* g=toppingParticle(i))return project(*g);
        auto g=freshPiece(i,std::max(landedPieces,i+1));
        return project(g);
    }

    void finishPot(bool servedToBox=true){
        if(servedToBox)boxedToppings=toppings;
        toppings.count=landedPieces=mixedPieces=0;
        heavyWorked=heavyTarget=0;heavyPile=heavyReady=heavyFinalToss=completedHeavy=false;lastEffort=lastHeavyMove=-100;
        resetRibbon();
        for(auto& p:pieces)p.id=-1;
        visible={};bed.fill(0);
        for(auto& burst:rain){
            if(servedToBox){burst.forBox=true;burst.landed=true;}
            else burst=Sprinkle{};
        }
        for(auto& t:landedAt)t=-100;
        foldedAt.fill(-100);
        shapeRicePile({});
        for(auto& g:grains){g.phase=GrainPhase::resting;g.opacity=1;g.deposited=false;g.fresh=true;g.flatTower=false;placeAtRest(g);}
    }
    void restorePot(const PortionBag& amounts,int cookedTosses=0,int worked=0,int target=0,bool qualified=false){
        qualified=qualified && heavyAllowed;
        if(!heavyAllowed)worked=target=0;
        lastPan=pan;panStep={};
        tossing=heavyReady=heavyFinalToss=completedHeavy=false;lastEffort=lastHeavyMove=-100;resetStroke();
        resetRibbon();
        heavyBaseHeight=16;
        heavyPile=qualified;bed.fill(0);
        for(auto& g:grains){g.phase=GrainPhase::resting;g.opacity=1;g.deposited=false;g.fresh=true;g.flatTower=false;placeAtRest(g);}
        visible=amounts;toppings.restore(amounts);landedPieces=toppings.count;
        mixedPieces=0;heavyTarget=std::clamp(target,0,5000)/1000.f;
        heavyWorked=std::min(heavyTarget,std::clamp(worked,0,5000)/1000.f);
        for(auto& p:pieces)p.id=-1;
        layoutFreshPieces();
        if(cookedTosses>0 && !qualified)restoreMixedPile();
        if(heavyPile)anchorTower();else updateHeavyPile();
        heavyReady=heavyPile && heavyTarget>0 && heavyWorked>=heavyTarget;
        for(auto& burst:rain)burst=Sprinkle{};
        for(auto& t:landedAt)t=-100;
    }
    void controls(bool mouse,bool slowFast){controls(mouse,!mouse,slowFast);}
    void controls(bool mouse,bool keyboard,bool slowFast){
        if(mouseTossEnabled!=mouse || keyTossEnabled!=keyboard || slowFastGesture!=slowFast)resetStroke();
        mouseTossEnabled=mouse;keyTossEnabled=keyboard;slowFastGesture=slowFast;
    }
    bool keyToss(){
        if(!keyTossEnabled || tossing || (isHeavy() && (!heavyReady || completedHeavy)))return false;
        const float length=pan.length();startToss(length>1?pan*(-1/length):Vec{-1,0});activity=now;return true;
    }
    void keyCharge(bool held,float dt){
        if(!keyTossEnabled || !held || dt<=0 || tossing || !isHeavy() || heavyReady || completedHeavy)return;
        if(heavyTarget==0)heavyTarget=heavySeconds();
        heavyWorked=std::min(heavyTarget,heavyWorked+dt*heavyEfficiency);
        activity=lastHeavyMove=now;if(now-lastEffort>.22)lastEffort=now;
        if(heavyWorked>=heavyTarget){heavyReady=true;resetStroke();}
    }
    void updateInput(Vec delta,float dt,bool keyHeld){
        const float worked=heavyWorked;
        pointer(delta,dt);
        // Both inputs share one frame of heavy-pot work, even when used together.
        if(heavyWorked==worked)keyCharge(keyHeld,dt);
    }
    void pointer(Vec delta,float dt){
        if(dt<=0)return;
        float length=delta.length(),speed=length/dt;
        cat.speed=speed;
        if(speed>5)cat.lastMove=activity=now;
        if(length>0){
            float load=isHeavy()?1.f:0.f;
            panTarget=(panTarget+delta*(.18f-.078f*load)).limited(16);
            if(load==0)pan=panTarget;
        }
        // Continue mouse following during a toss. Only new toss gestures wait
        // for the current flight to finish.
        if(tossing)return;
        if(!mouseTossEnabled){ribbonTarget=0;resetStroke();return;}
        const float window=slowFastGesture?.13f:.50f;
        if(isHeavy()){
            ribbonTarget=std::clamp((delta.x+delta.y*.35f)/dt*.001f,-.85f,.85f);
            if(completedHeavy)return;
            if(!heavyReady){
                resetStroke();
                if(speed<300 || length<1.5f)return;
                if(now-lastShakeSample>.20 || delta.dot(heavyAxis)<-.3f*length){
                    heavyAxis=delta*(1/length);lastHeavyTurn=now;
                }
                lastShakeSample=now;
                if(now-lastHeavyTurn>.35)return;
                if(heavyTarget==0)heavyTarget=heavySeconds();
                heavyWorked=std::min(heavyTarget,heavyWorked+dt*heavyEfficiency);
                lastHeavyMove=now;
                if(now-lastEffort>.22)lastEffort=now;
                if(heavyWorked>=heavyTarget){heavyReady=true;resetStroke();}
                return;
            }
        }
        if(length==0){
            if(pullTime>0){
                pullTime+=dt;
                if(pullTime>window){
                    if(pull.length()>6)adoptStroke(pull,pullSampleTime);
                    else{pull={};pullTime=pullSampleTime=0;}
                }
            }
            return;
        }
        const Vec axis=sent.length()>0?sent*(1/sent.length()):Vec{};
        const float along=delta.dot(axis);
        if(sent.length()>=(slowFastGesture?72.f:24.f) && along<-.62f*length){
            turn={};turnTime=0;pullTime+=dt;pullSampleTime+=dt;pull=pull+delta;
            float travel=pull.length();
            const float returnDistance=-pull.dot(axis);
            const float returnSpeed=returnDistance/pullTime;
            // An intentional toss is a faster return after the send. Absolute
            // speed alone also accepts ordinary constant-speed stirring.
            if(pullTime<=window && returnDistance>=(slowFastGesture?28.f:12.f) && returnSpeed>=(slowFastGesture?620.f:70.f) && returnSpeed>=sentPeakSpeed*(slowFastGesture?1.70f:.90f))
                startToss(pull*(1/travel));
            else if(pullTime>window)adoptStroke(pull,pullSampleTime);
        }else{
            if(sent.length()>0 && along<length*.58f){
                turn=turn+delta;turnTime+=dt;
                if(turn.length()>=10)adoptStroke(turn,turnTime);
            }else{
                sampleSendSpeed(turn.length()+length,turnTime+dt);
                sent=(sent+turn+delta).limited(160);turn={};turnTime=0;
            }
            pull={};pullTime=pullSampleTime=0;
        }
    }
    void season(double time,int id=0){
        activity=time;
        if(id<0){if(!tossing)resetStroke();return;}
        ++trayArrangements[id];
        bool left=isSeasoning(id);cat.key(time,left);
        if(needsSpoon(id) && time-scoopStart>=.30){scoopStart=time;scoopKind=id;}
        handTray[left?0:1]=id;
        auto& burst=rain[pours++%rain.size()];
        if(!burst.landed)land(burst);
        auto first=toppings.count;
        if(isPowder(id))first=first/ToppingPile::perRow*ToppingPile::perRow+(pours*7u)%(ToppingPile::perRow-2);
        burst={time,id,first,false};
        if(stacks(id))toppings.add(id);
        if(!tossing)resetStroke();
    }
    bool step(float dt){
        for(auto& burst:rain)if(!burst.landed && now-burst.start>=.30)land(burst);
        float load=isHeavy()?1.f:0.f;
        pan=pan+(panTarget-pan)*(1-std::exp(-dt*(9+34*(1-load))));
        if(tossing)beat+=dt;
        panStep=dt>0?pan-lastPan:Vec{};lastPan=pan;
        if(isHeavy())stepRibbon(dt);
        for(auto& g:grains)registerGrounded(g);
        const auto first=firstPiece();
        for(auto i=first;i<landedPieces;++i){
            auto& p=pieces[i%ToppingPile::capacity];if(p.id==i)registerGrounded(p.grain);
        }
        Vec centroid{};float height=0;int flying=0;bool waiting=false;
        auto update=[&](Grain& g){
            stepParticle(g,dt);
            if(g.phase==GrainPhase::climbing || g.phase==GrainPhase::airborne){
                centroid=centroid+g.pos;height+=g.z;++flying;
            }
            waiting|=g.phase!=GrainPhase::resting && g.phase!=GrainPhase::settling && g.phase!=GrainPhase::gone;
        };
        for(auto& g:grains)update(g);
        for(auto i=first;i<landedPieces;++i){
            auto& p=pieces[i%ToppingPile::capacity];
            if(p.id==i)update(p.grain);
        }
        food=flying?centroid*(1.f/flying):pan;z=flying?height/flying:0;
        cat.idleAllowed=!isHeavy();
        cat.step(dt,now,activity,food.x,z,tossing);
        updateHeavyPile();
        if(!tossing || beat<.56f || waiting)return false;
        cat.catchFood();
        tossing=false;completedHeavy=heavyFinalToss;heavyFinalToss=false;
        return true;
    }

private:
    static constexpr int ribbonCount=10;
    struct RibbonJoint {float angle=0,speed=0,displayAngle=0;};
    std::array<RibbonJoint,ribbonCount> ribbon{};
    std::array<Vec,ribbonCount> ribbonSpine{};
    float ribbonTarget=0,ribbonHeight=180;
    bool tossing=false,heavyPile=false,heavyReady=false,heavyFinalToss=false;
    float heavyBaseHeight=16,riceAnchorRim=40;
    Vec lastPan{},panStep{};
    Vec sent{},turn{},pull{},rollAxis{};
    float pullTime=0,beat=0;
    float sentSpeed=0,sentPeakSpeed=0,turnTime=0,pullSampleTime=0;
    double lastHeavyMove=-100;
    Vec heavyAxis{};
    double lastHeavyTurn=-100,lastShakeSample=-100;
    std::array<float,19*19> bed{};
    std::minstd_rand pileRandom;
    float range(float low,float high){return std::uniform_real_distribution<float>(low,high)(pileRandom);}
    long long firstPiece() const {
        return std::max(bottomRow(landedPieces,36)*ToppingPile::perRow,
                        toppings.count-ToppingPile::capacity);
    }
    void resetRibbon(){
        ribbon={};ribbonTarget=0;ribbonHeight=180;
        for(int i=0;i<ribbonCount;++i)ribbonSpine[i]={0,ribbonHeight*i/(ribbonCount-1)};
    }
    void stepRibbon(float dt){
        auto previous=ribbon;
        float height=140;
        for(auto i=firstPiece();i<landedPieces;++i)
            if(auto* g=toppingParticle(i))height=std::max(height,g->restLayer-heavyBaseHeight);
        ribbonHeight+=(std::min(340.f,height)-ribbonHeight)*(1-std::exp(-dt*10));
        // Angles travel up the chain with spring lag. On reversal the lower
        // joints turn first while the tip still curls in the old direction.
        for(int i=1;i<ribbonCount;++i){
            const float follow=i==1?ribbonTarget:previous[i-1].angle;
            auto& joint=ribbon[i];
            joint.speed+=((follow-joint.angle)*165-joint.speed*11)*dt;
            joint.angle=std::clamp(joint.angle+joint.speed*dt,-.95f,.95f);
            // Preserve the curl's range while the visible mass follows more
            // slowly, filtering out rapid flutter and sharp rebounds.
            joint.displayAngle+=(joint.angle-joint.displayAngle)*(1-std::exp(-dt*10));
        }
        ribbonSpine[0]={};
        const float length=ribbonHeight/(ribbonCount-1);
        for(int i=1;i<ribbonCount;++i)
            ribbonSpine[i]=ribbonSpine[i-1]+Vec{std::sin(ribbon[i].displayAngle)*length,std::cos(ribbon[i].displayAngle)*length};
    }
    void anchorTower(){
        resetRibbon();
        // Flatten the heavy tower's front/back axis while preserving its
        // current screen silhouette. Ordinary bowl physics stays untouched.
        float base=0;int samples=0;
        for(auto i=std::max(firstPiece(),mixedPieces);i<landedPieces && samples<12;++i){
            const auto* g=toppingParticle(i);if(!g)continue;
            auto spot=toppingSpot(i-mixedPieces,bottomRow(landedPieces-mixedPieces,36),
                                  landedPieces-mixedPieces,28,62,8);
            base+=g->z-(g->pos.y-pan.y)*cameraDepth()/cameraUp()+spot.offset.y/cameraUp();++samples;
        }
        if(samples)heavyBaseHeight=std::clamp(base/samples,8.f,64.f);
        bed.fill(0);
        auto flatten=[&](Grain& g){
            g.z-=(g.pos.y-pan.y)*cameraDepth()/cameraUp();
            g.pos.y=pan.y;g.velocity.y=0;g.restOffset.y=0;
            g.layer=g.restLayer=g.z-surface(g.pos);
            g.towerOffset=g.pos-pan;g.deposited=false;registerGrounded(g);
        };
        // Capture the existing rice footprint without moving or reshaping it.
        // Keep that footprint attached to the opening as the bowl pitches.
        riceAnchorRim=rimHeight();
        for(auto& g:grains){
            const Vec local=g.pos-pan;
            g.riceAnchor={local.x,38+local.y*cameraDepth()-g.z*cameraUp()};
            g.towerOffset=local;g.restLayer=g.layer;g.velocity={};
            g.flatTower=false;g.deposited=false;registerGrounded(g);
        }
        for(auto i=firstPiece();i<landedPieces;++i){
            auto& p=pieces[i%ToppingPile::capacity];if(p.id==i){flatten(p.grain);p.grain.flatTower=true;}
        }
    }
    Vec groundVelocity() const {
        Vec velocity{};int count=0;
        auto include=[&](const Grain& g){
            if(g.phase==GrainPhase::resting || g.phase==GrainPhase::settling){velocity=velocity+g.velocity;++count;}
        };
        for(const auto& g:grains)include(g);
        for(auto i=firstPiece();i<landedPieces;++i)if(auto* g=toppingParticle(i))include(*g);
        return count?velocity*(1.f/count):Vec{};
    }
    void placeAtRest(Grain& g){
        g.pos=pan+g.restOffset+pan*.9f;g.velocity={};g.layer=g.restLayer;
        g.z=surface(g.pos)+g.layer;
    }
    Grain freshPiece(long long i,long long count) const {
        const long long start=std::min(mixedPieces,i);
        const long long freshCount=std::max(0LL,count-start);
        auto spot=toppingSpot(i-start,bottomRow(freshCount,36),freshCount,28,62,8);
        float seed=float(i%113)*2.399963f;
        float radius=std::sqrt(float((i*7)%12+.6f)/12.f);
        Grain g;
        g.variation=float((i*43+17)%103)/103.f;
        g.home={std::cos(seed)*radius*34,std::sin(seed)*radius*23};
        if(heavyPile){
            g.flatTower=true;
            g.restOffset={spot.offset.x,0};
            g.restLayer=heavyBaseHeight+std::max(2.f,-spot.offset.y/cameraUp())-surface(pan+g.restOffset);
        }else{
            // The pile grows in the drawing plane, without an independent
            // front/back offset for each newly added ingredient.
            g.restOffset={spot.offset.x,0};
            g.restLayer=std::max(2.f,-spot.offset.y/cameraUp())+bedHeight(g.restOffset);
        }
        g.angle=seed;g.volume=2.6f;
        g.pos=pan+g.restOffset+pan*.9f;
        if(heavyPile)g.pos.y=pan.y;
        g.layer=g.restLayer;g.z=surface(g.pos)+g.layer;
        return g;
    }
    void layoutFreshPieces(){
        const auto visibleFirst=firstPiece();
        const auto first=std::max(visibleFirst,mixedPieces);
        for(auto& p:pieces)if(p.id>=0 && p.id<visibleFirst){
            if(p.grain.deposited)deposit(p.grain.bedOffset,-p.grain.volume);
            p.grain.deposited=false;p.id=-1;
        }
        const Vec velocity=groundVelocity();
        // Build the new mound on the existing rice and mixed ingredients.
        for(auto i=first;i<landedPieces;++i){
            auto& p=pieces[i%ToppingPile::capacity];
            if(p.id==i && p.grain.deposited){deposit(p.grain.bedOffset,-p.grain.volume);p.grain.deposited=false;}
        }
        for(auto i=first;i<landedPieces;++i){
            auto& p=pieces[i%ToppingPile::capacity];
            auto g=freshPiece(i,landedPieces);
            if(p.id==i){
                const Vec growth=g.restOffset-p.grain.restOffset;
                p.grain.pos=p.grain.pos+growth;
                if(isHeavy() && !tossing)p.grain.towerOffset=p.grain.towerOffset+growth;
                p.grain.restOffset=g.restOffset;p.grain.restLayer=g.restLayer;
            }else{p.id=i;p.grain=g;p.grain.velocity=velocity;p.grain.towerOffset=g.pos-pan;}
        }
        for(auto i=first;i<landedPieces;++i)registerGrounded(pieces[i%ToppingPile::capacity].grain);
    }
    void land(Sprinkle& burst){
        ++visible[burst.variety];landedAt[burst.variety]=now;burst.landed=true;
        if(stacks(burst.variety)){
            landedPieces=std::max(landedPieces,burst.firstPiece+sprinklePieces(burst.variety));
            layoutFreshPieces();
        }
    }
    float bedHeight(Vec p) const {
        float x=std::clamp(9+p.x/9,0.f,17.99f),y=std::clamp(9+p.y/9,0.f,17.99f);
        int ix=int(x),iy=int(y);float fx=x-ix,fy=y-iy;
        float a=bed[iy*19+ix]*(1-fx)+bed[iy*19+ix+1]*fx;
        float b=bed[(iy+1)*19+ix]*(1-fx)+bed[(iy+1)*19+ix+1]*fx;
        return std::max(0.f,a+(b-a)*fy);
    }
    void deposit(Vec p,float volume){
        int left=std::max(0,int(std::floor(9+(p.x-19)/9)));
        int right=std::min(18,int(std::ceil(9+(p.x+19)/9)));
        int back=std::max(0,int(std::floor(9+(p.y-19)/9)));
        int front=std::min(18,int(std::ceil(9+(p.y+19)/9)));
        for(int y=back;y<=front;++y)for(int x=left;x<=right;++x){
            float d=(p-Vec{(x-9)*9.f,(y-9)*9.f}).length();
            bed[y*19+x]+=std::max(0.f,1-d/19.f)*volume;
        }
    }
    void registerGrounded(Grain& g){
        if(g.deposited || (g.phase!=GrainPhase::resting && g.phase!=GrainPhase::settling))return;
        g.bedOffset=g.pos-pan;g.deposited=true;deposit(g.bedOffset,g.volume);
    }
    void restoreMixedPile(){
        std::array<Grain*,grainCount+ToppingPile::capacity> all{};size_t n=0;
        for(auto& g:grains)all[n++]=&g;
        for(auto i=firstPiece();i<landedPieces;++i)all[n++]=&pieces[i%ToppingPile::capacity].grain;
        std::shuffle(all.begin(),all.begin()+n,pileRandom);bed.fill(0);
        for(size_t i=0;i<n;++i){
            auto& g=*all[i];float a=range(0,6.283f),r=std::sqrt(range(0,1));
            g.fresh=false;
            g.restOffset={std::cos(a)*r*52,std::sin(a)*r*39};
            g.restLayer=bedHeight(g.restOffset)+1;
            placeAtRest(g);g.bedOffset=g.pos-pan;g.deposited=true;
            deposit(g.bedOffset,g.volume);
        }
        mixedPieces=landedPieces;
    }
    BowlPoint bowlPoint(const Grain& g) const {
        // Express the independent airborne point in the bowl's current frame.
        // Moving the receiving bowl changes contact, never the flight itself.
        const auto view=currentView();
        const Vec screen=project(g)-Vec{190+pan.x,218+pan.y*kitchenIso};
        const float c=std::cos(view.angle),s=std::sin(view.angle);
        const float x=c*screen.x+s*screen.y;
        const float y=-s*screen.x+c*screen.y-38;
        const float forward=depth(g)-pan.y*kitchenUp;
        return {{x,y*view.depth+forward*view.up},-y*view.up+forward*view.depth};
    }
    void stepParticle(Grain& g,float dt){
        if(g.phase==GrainPhase::gone)return;
        if(isHeavy() && !tossing && (g.phase==GrainPhase::resting || g.phase==GrainPhase::settling)){
            if(!g.flatTower){
                // Rice is one stable base in heavy mode. Added toppings and
                // ribbon motion must not scatter its particles independently.
                deposit(g.bedOffset,-g.volume);
                g.pos=pan+g.towerOffset;g.velocity={};g.layer=g.restLayer;
                g.z=surface(g.pos)+g.layer;
                g.bedOffset=g.towerOffset;deposit(g.bedOffset,g.volume);
                g.phase=GrainPhase::resting;
                return;
            }
            // A heavy heap behaves like a flexible stack. Its upper layers lag
            // behind the base, with bounded sway that keeps the stack upright.
            deposit(g.bedOffset,-g.volume);
            const float flex=std::clamp(g.layer/160.f,0.f,1.f);
            const Vec anchor=pan+g.towerOffset;
            const Vec goal=anchor-pan*(.35f*flex);
            g.velocity=g.velocity+((goal-g.pos)*(150-95*flex)-g.velocity*(20-7*flex))*dt;
            g.pos=g.pos+g.velocity*dt;
            const float limit=4+12*flex;
            Vec sway=g.pos-anchor;
            if(sway.length()>limit){
                Vec normal=sway*(1/sway.length());g.pos=anchor+normal*limit;
                g.velocity=g.velocity-normal*std::max(0.f,g.velocity.dot(normal));
            }
            Vec local=(g.pos-pan).limited(76);g.pos=pan+local;
            if(g.flatTower){g.pos.y=pan.y;g.velocity.y=0;local.y=0;}
            g.layer+=(g.restLayer-g.layer)*std::min(1.f,dt*12);
            g.z=surface(g.pos)+g.layer;
            deposit(local,g.volume);g.bedOffset=local;
            g.phase=g.velocity.length()<3?GrainPhase::resting:GrainPhase::settling;
            return;
        }
        if(g.phase==GrainPhase::settling || g.phase==GrainPhase::resting){
            // Once food has landed, gravity remains active through subsequent
            // stirring. There is no spring pulling it back to its impact point.
            Vec local=g.pos-pan;
            deposit(g.bedOffset,-g.volume);
            Vec slope=local*(76.f/(cameraUp()*81.f*81.f));
            // Pressure from neighbouring food prevents the moving mass from
            // collapsing into one point at the bottom of the bowl.
            Vec pressure{bedHeight(local+Vec{4,0})-bedHeight(local-Vec{4,0}),
                         bedHeight(local+Vec{0,4})-bedHeight(local-Vec{0,4})};
            slope=slope+pressure*(.35f/8);
            // Friction transfers the bowl's movement to grounded food while
            // retaining its own momentum when the player reverses or stops.
            g.velocity=g.velocity+panStep*18;
            g.velocity=g.velocity-slope*(4100.f/(1+slope.dot(slope))*dt);
            g.velocity=g.velocity*std::exp(-18.f*dt);
            g.pos=g.pos+g.velocity*dt;local=g.pos-pan;
            if(local.length()>76){
                Vec normal=local*(1/local.length());g.pos=pan+normal*76;local=g.pos-pan;
                g.velocity=g.velocity-normal*std::max(0.f,g.velocity.dot(normal));
            }
            // Move the actual deposited volume with the particle. Its former
            // contact point must not leave a floating support surface behind.
            if(g.fresh)g.layer+=(g.restLayer-g.layer)*std::min(1.f,dt*12);
            else g.layer=g.restLayer=std::min(g.restLayer,bedHeight(local)+1);
            g.z=surface(g.pos)+g.layer;
            deposit(local,g.volume);g.bedOffset=local;
            if(g.velocity.length()<6 && slope.length()<.10f && panStep.length()<.0001f){
                g.phase=GrainPhase::resting;g.velocity={};
            }else g.phase=GrainPhase::settling;
            return;
        }
        if(g.phase==GrainPhase::climbing){
            g.clock+=dt;float t=std::min(1.f,g.clock/g.climbTime),u=1-t;
            Vec low=g.lift+rollAxis*24,lip=pan+g.lip,high=lip-g.releaseDrift*(g.climbTime/3);
            g.pos=g.lift*(u*u*u)+low*(3*u*u*t)+high*(3*u*t*t)+lip*(t*t*t);
            float smooth=t*t*(3-2*t);
            g.z=g.liftZ+(surface(lip)+g.layer-g.liftZ)*smooth+20*t*t*t;
            if(g.clock>=g.climbTime){
                g.flightView=currentView();
                g.phase=GrainPhase::airborne;
                g.velocity=g.releaseDrift;
                g.vz=tossLaunchSpeed(g);
            }
            return;
        }
        g.pos=g.pos+g.velocity*dt;
        constexpr float gravity=4100;
        g.z+=g.vz*dt-.5f*gravity*dt*dt;g.vz-=gravity*dt;g.angle+=g.spin*dt;
        const auto point=bowlPoint(g);
        Vec local=point.offset;
        if(g.phase==GrainPhase::airborne && local.length()>80 && point.height<=38/cameraUp())
            g.phase=GrainPhase::spilling;
        if(g.phase==GrainPhase::spilling){
            g.opacity=std::max(0.f,g.opacity-dt/.055f);
            if(g.opacity==0)g.phase=GrainPhase::gone;
            return;
        }
        float contact=surface(pan+local)+bedHeight(local)+1;
        if(g.vz<0 && local.length()<=80 && point.height<=contact){
            constexpr float sample=1.f/120;
            Grain ahead=g;ahead.pos=ahead.pos+g.velocity*sample;ahead.z+=g.vz*sample;
            Vec tangent=(bowlPoint(ahead).offset-local)*(1/sample);
            g.phase=GrainPhase::settling;g.clock=0;g.z=contact;
            g.fresh=false;
            g.pos=pan+local;
            g.layer=g.restLayer=contact-surface(g.pos);
            deposit(local,g.volume);g.bedOffset=local;g.deposited=true;
            g.velocity=tangent*.32f;
        }
    }
    void shapeRicePile(Vec tossAxis){
        Vec center=Vec{range(-5,5),range(-3,3)}-tossAxis*3;
        Vec crest{range(-.42f,.42f),range(-.38f,.38f)};
        float turn=range(0,6.283f),lobe=range(0,6.283f),skew=range(-.32f,.32f);
        float width=range(27,34),depth=range(18,23),peak=range(10,18);
        for(size_t i=0;i<grains.size();++i){
            auto& g=grains[i];float a=g.azimuth+turn+range(-.14f,.14f);
            float radius=std::pow((i+.5f)/grains.size(),.62f);
            float r=radius*(1+.15f*std::cos(3*a+lobe)+.09f*std::sin(2*a-turn));
            Vec p{r*std::cos(a),r*std::sin(a)};
            g.restOffset=center+Vec{width*(p.x+skew*p.y)+range(-1.4f,1.4f),depth*p.y+range(-1.2f,1.2f)};
            Vec slope=p-crest;float thickness=std::max(0.f,1-.85f*slope.dot(slope));
            g.restLayer=2+thickness*peak*range(.35f,1)+range(0,2);
        }
    }
    void resetStroke(){
        sent={};turn={};pull={};pullTime=0;
        sentSpeed=sentPeakSpeed=turnTime=pullSampleTime=0;
    }
    void adoptStroke(Vec stroke,float duration){
        resetStroke();sent=stroke.limited(160);
        sampleSendSpeed(stroke.length(),duration);
    }
    void sampleSendSpeed(float distance,float duration){
        const float speed=distance/std::max(.001f,duration);
        if(sentSpeed==0)sentSpeed=speed;
        else sentSpeed+=(speed-sentSpeed)*(1-std::exp(-duration/.06f));
        // Retain the recent send speed through a gentle turn. A brief slowdown
        // or pause must not make a same-speed return look like a fast pull.
        sentPeakSpeed=std::max(sentSpeed,sentPeakSpeed*std::exp(-duration/.5f));
    }
    void launchParticle(Grain& g){
        g.deposited=false;g.fresh=false;
        if(g.phase!=GrainPhase::resting && g.phase!=GrainPhase::settling)return;
        g.phase=GrainPhase::climbing;g.clock=0;g.lift=g.pos;g.liftZ=g.z;
        g.climbTime=.123f-.00050f*g.home.dot(rollAxis)+.012f*g.variation;
        g.lip=rollAxis*36+g.home*.72f;
        // One common returning arc keeps the main mass within the receiving bowl.
        g.releaseDrift=rollAxis*(-142-20*g.variation)+g.home*1.3f;
        g.spin=-rollAxis.x*(5+8*g.variation)+rollAxis.y*4;
    }
    void startToss(Vec axis){
        ++tossSerial;
        heavyFinalToss=heavyPile && heavyReady;
        if(heavyFinalToss){
            // Convert the visible rice base and curled tower into takeoff
            // coordinates before flight takes over. No straightening jump.
            const auto pose=wokPose();const float c=std::cos(pose.angle),s=std::sin(pose.angle);
            auto bake=[&](Grain& g){
                if(g.phase!=GrainPhase::resting && g.phase!=GrainPhase::settling)return;
                const Vec p=project(g)-pose.center;
                const float x=c*p.x+s*p.y,y=-s*p.x+c*p.y;
                g.angle=drawingAngle(g);g.pos.x=pan.x+x;
                g.z=(38+(g.pos.y-pan.y)*cameraDepth()-y)/cameraUp();
                g.layer=g.restLayer=g.z-surface(g.pos);g.flatTower=false;
            };
            for(auto& g:grains)bake(g);
            for(auto i=firstPiece();i<landedPieces;++i){
                auto& p=pieces[i%ToppingPile::capacity];if(p.id==i)bake(p.grain);
            }
        }
        rollAxis=axis;beat=0;tossing=true;completedHeavy=false;
        mixedPieces=landedPieces;bed.fill(0);resetStroke();
        for(auto& g:grains)launchParticle(g);
        for(auto i=firstPiece();i<landedPieces;++i)launchParticle(pieces[i%ToppingPile::capacity].grain);
    }
};
}
