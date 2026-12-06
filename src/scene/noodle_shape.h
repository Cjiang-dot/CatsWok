#pragma once
#include "core/wok_motion.h"
#include "core/svg_asset.h"


namespace art {
struct NoodleFlex {kitchen::Vec bend{};};
inline constexpr int noodleSegments=plugins::NoodleProfile::segments;
using NoodleCurve=std::array<kitchen::Vec,noodleSegments+1>;
inline bool thin(int kind){return staple(kind).base==plugins::Base::strand;}
inline float noodleRestLength(int kind){
    return staple(kind).noodles->length;
}
inline NoodleCurve noodleCurve(int kind,unsigned seed,NoodleFlex flex={}){
    NoodleCurve points{};
    const float phase=float((seed*37+11)%101)*.06221f;
    const float length=noodleRestLength(kind)+float(seed%5)-2;
    const float curl=(thin(kind)?1.10f:1.25f)+float(seed%4)*.08f;
    for(int i=1;i<int(points.size());++i){
        const float t=(i-.5f)/noodleSegments;
        const float angle=curl*std::sin(t*5.5f+phase)+.28f*std::sin(t*11+phase*.7f);
        points[i]=points[i-1]+kitchen::Vec{std::cos(angle),std::sin(angle)}*(length/noodleSegments);
    }
    constexpr int middle=noodleSegments/2;
    const auto center=points[middle];
    for(int i=0;i<int(points.size());++i){
        const float end=std::abs(float(i-middle))/middle;
        // The middle stays with its food particle; free ends lag and droop.
        points[i]=points[i]-center+flex.bend*(end*end*(i<middle?.85f:1.f));
    }
    return points;
}

// Display-only springs: the shared food particles still determine every
// contact, launch, landing and serving event.
struct NoodleVisuals {
    struct Strand {
        kitchen::Vec previous{},velocity{},lag{},lagVelocity{};
        bool initialized=false;
    };
    std::array<Strand,kitchen::grainCount> strands{};
    double lastTime=-1,lastBox=-100;
    Staples staples;
    void update(const kitchen::Motion& motion,const Staples& mask){
        const double elapsed=motion.now-lastTime;
        const bool reset=!(mask==staples) || motion.lastBox!=lastBox || lastTime<0 || elapsed>.15 || elapsed<0;
        if(!reset && elapsed<=0)return;
        const float dt=float(std::clamp(elapsed,0.0,.05));
        for(int i=0;i<kitchen::grainCount;++i){
            const auto part=staplePart(mask,i);
            if(staple(part.kind).base==plugins::Base::rigid || !stapleVisible(part))continue;
            auto& strand=strands[i];const auto& grain=motion.grains[i];const auto point=motion.project(grain);
            if(reset || !strand.initialized || (point-strand.previous).length()>70){
                strand={};strand.previous=point;strand.initialized=true;continue;
            }
            const auto measured=(point-strand.previous)*(1.f/std::max(.001f,dt));
            const auto velocity=strand.velocity+(measured-strand.velocity)*(1-std::exp(-dt*22));
            const auto acceleration=(velocity-strand.velocity)*(1.f/std::max(.001f,dt));
            auto drive=(acceleration*(-.0014f)+velocity*(-.006f)).limited(5);
            if(grain.phase==kitchen::GrainPhase::airborne)drive.y+=2.2f;
            const int steps=std::max(1,int(std::ceil(dt*120)));const float step=dt/steps;
            for(int s=0;s<steps;++s){
                strand.lagVelocity=strand.lagVelocity+((drive-strand.lag)*145-strand.lagVelocity*22)*step;
                strand.lag=strand.lag+strand.lagVelocity*step;
            }
            strand.previous=point;strand.velocity=velocity;
        }
        lastTime=motion.now;lastBox=motion.lastBox;staples=mask;
    }
    NoodleFlex local(int index,float angle) const{
        const auto lag=strands[index].lag;const float c=std::cos(angle),s=std::sin(angle);
        return {{c*lag.x+s*lag.y,-s*lag.x+c*lag.y}};
    }
};
}
