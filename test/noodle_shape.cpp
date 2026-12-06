#include "scene/noodle_shape.h"
#include <cstdio>
#include <cstdlib>

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
int main(){
    auto& r=plugins::content();int riceNoodles=r.local.at(r.find("core:staple/rice-noodle")),wideNoodles=r.local.at(r.find("core:staple/wide-noodle"));
    const auto& strand=staple(riceNoodles);
    const auto& ribbon=staple(wideNoodles);
    require(strand.noodles && strand.art.svg && strand.art.svg->count==6 &&
                strand.art.svg->layers[2].count==2 && strand.noodles->length==36,
            "The compact strand rail lost its endpoints or length");
    require(ribbon.noodles && ribbon.art.svg && ribbon.art.svg->count==2 &&
                ribbon.art.svg->layers[0].count==5 && ribbon.noodles->length==34,
            "The compact ribbon lost its edges or length");
    for(int i=0;i<=art::noodleSegments;++i){
        const auto a=ribbon.noodles->rails[0][i];
        const auto b=ribbon.noodles->rails[1][art::noodleSegments-i];
        require(std::abs(a.x-b.x)<.0001f && a.y==2.45f && b.y==-2.45f,
                "Sampling detached the two sides of the ribbon");
    }
    for(int kind:{riceNoodles,wideNoodles})for(unsigned seed=0;seed<208;++seed){
        const auto rest=art::noodleCurve(kind,seed),bent=art::noodleCurve(kind,seed,{{3,4}});
        float length=0,curve=0;
        for(int i=0;i<13;++i){
            require(std::isfinite(rest[i].x) && std::isfinite(rest[i].y) && rest[i].length()<30,"A noodle curve exceeds the intended sprite footprint");
            if(i)length+=(rest[i]-rest[i-1]).length();
            if(i>0 && i<12){const auto a=rest[i]-rest[i-1],b=rest[i+1]-rest[i];curve+=std::abs(a.x*b.y-a.y*b.x);}
        }
        require(length>=31.999f && length<=38.001f && curve>8,"Noodles are straight or lost their long-strand silhouette");
        require((bent[6]-rest[6]).length()==0 && (bent[12]-rest[12]).length()>4.9f,"Noodle deformation moves the particle center or leaves the ends rigid");
    }
    kitchen::Motion motion;art::NoodleVisuals visuals;Staples mask;mask.items={riceNoodles,wideNoodles};
    visuals.update(motion,mask);float maximum=0;
    for(int i=0;i<70;++i){
        motion.now+=1./120;
        const float shift=i<15?float(i)*.9f:(i<30?float(30-i)*.9f:0);
        for(auto& grain:motion.grains)grain.pos.x=grain.home.x+shift;
        visuals.update(motion,mask);maximum=std::max(maximum,visuals.strands[0].lag.length());
    }
    require(maximum>.3f && maximum<8,"Noodle ends do not respond to motion or bend beyond their visual limit");
    for(int i=0;i<240;++i){motion.now+=1./120;visuals.update(motion,mask);}
    require(visuals.strands[0].lag.length()<.001f,"Idle noodles continue to wiggle");
    const auto settled=visuals.strands[0].lag;
    for(int i=0;i<20;++i)visuals.update(motion,mask);
    require((visuals.strands[0].lag-settled).length()==0,"Repainting advances the noodle simulation without a new frame");
    motion.grains[0].phase=kitchen::GrainPhase::airborne;
    for(int i=0;i<90;++i){motion.now+=1./120;visuals.update(motion,mask);}
    require(visuals.strands[0].lag.y>2,"Airborne noodle ends do not droop under gravity");
    motion.grains[0].phase=kitchen::GrainPhase::resting;motion.lastBox=motion.now;motion.now+=1./120;
    visuals.update(motion,mask);
    require(visuals.strands[0].lag.length()==0,"A new pot inherits the previous meal's deformation");
    std::printf("Curved strands, anchored centers, delayed tips (peak %.2f), gravity, idle settling and pot resets passed.\n",maximum);
}
