#pragma once
#include "core/wok_motion.h"
#include "core/svg_asset.h"
#include "catswok_svg_assets.inc"

namespace art {
struct NoodleFlex {kitchen::Vec bend{};};
using NoodleCurve=std::array<kitchen::Vec,13>;
inline constexpr auto* thinNoodleArt=svg_asset::compiled::find("staples/rice-noodle");
inline constexpr auto* wideNoodleArt=svg_asset::compiled::find("staples/wide-noodle");
// Each SVG rail binds one vertex to each spring sample. The second edge of
// the closed ribbon runs back toward its first vertex, in outline order.
constexpr bool noodleRailsFit(){
    constexpr auto knots=NoodleCurve{}.size();
    if(!thinNoodleArt || thinNoodleArt->count!=6 || !wideNoodleArt || wideNoodleArt->count!=2)return false;
    for(auto asset:{thinNoodleArt,wideNoodleArt})for(std::size_t l=0;l<asset->count;++l){
        const auto& layer=asset->layers[l];
        const bool closed=asset==wideNoodleArt && l==0;
        if(layer.count!=(closed?2*knots+1:knots) || layer.commands[0].op!=svg_asset::Op::move)return false;
        for(std::size_t i=1;i<layer.count;++i){
            const auto expected=closed && i==2*knots?svg_asset::Op::close:svg_asset::Op::line;
            if(layer.commands[i].op!=expected)return false;
        }
    }
    return true;
}
static_assert(noodleRailsFit(),"A noodle SVG needs one vertex per bend sample on each rail");
inline constexpr float noodleRestLength(int kind){
    const auto* center=kind==riceNoodles?thinNoodleArt->layers[2].commands:wideNoodleArt->layers[0].commands;
    return center[NoodleCurve{}.size()-1].p[0]-center[0].p[0];
}
inline NoodleCurve noodleCurve(int kind,unsigned seed,NoodleFlex flex={}){
    NoodleCurve points{};
    const float phase=float((seed*37+11)%101)*.06221f;
    const float length=noodleRestLength(kind)+float(seed%5)-2;
    const float curl=(kind==riceNoodles?1.10f:1.25f)+float(seed%4)*.08f;
    for(int i=1;i<int(points.size());++i){
        const float t=(i-.5f)/12;
        const float angle=curl*std::sin(t*5.5f+phase)+.28f*std::sin(t*11+phase*.7f);
        points[i]=points[i-1]+kitchen::Vec{std::cos(angle),std::sin(angle)}*(length/12);
    }
    const auto center=points[6];
    for(int i=0;i<int(points.size());++i){
        const float end=std::abs(float(i-6))/6;
        // The middle stays with its food particle; free ends lag and droop.
        points[i]=points[i]-center+flex.bend*(end*end*(i<6?.85f:1.f));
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
    unsigned staples=0;
    void update(const kitchen::Motion& motion,unsigned mask){
        const double elapsed=motion.now-lastTime;
        const bool reset=mask!=staples || motion.lastBox!=lastBox || lastTime<0 || elapsed>.15 || elapsed<0;
        if(!reset && elapsed<=0)return;
        const float dt=float(std::clamp(elapsed,0.0,.05));
        for(int i=0;i<kitchen::grainCount;++i){
            const auto part=staplePart(mask,i);
            if((part.kind!=riceNoodles && part.kind!=wideNoodles) || !stapleVisible(part))continue;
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
