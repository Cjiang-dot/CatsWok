#pragma once
#include "art_primitives.h"
#include "noodle_shape.h"
#include "svg_asset.h"

namespace art {
inline unsigned riceTint(unsigned a,unsigned b,float t){
    unsigned result=0;
    for(unsigned shift:{0u,8u,16u}){
        float x=float((a>>shift)&255),y=float((b>>shift)&255);
        result|=unsigned(x+(y-x)*t)<<shift;
    }
    return result;
}

inline unsigned foodTint(unsigned base,const Portions& p,float blend){
    const float brown=std::min(.63f,float(std::log1p(double(p[darkSoy])))*.20f+
        float(std::log1p(double(p[soybeanPaste])))*.12f+float(std::log1p(double(p[oyster])))*.10f);
    const float red=std::min(.35f,float(std::log1p(double(p[chiliOil])))*.13f);
    const float cooked=.25f+.75f*std::clamp(blend/90.f,0.f,1.f);
    return riceTint(riceTint(base,0x986334,brown*cooked),0xC65C2C,red*cooked);
}
inline void noodlePath(GraphicsPath& path,const NoodleCurve& points){
    for(int i=0;i<12;++i){
        const auto a=points[i],b=points[i+1];
        const auto before=points[std::max(0,i-1)],after=points[std::min(12,i+2)];
        const auto c=a+(b-before)*(1.f/6),d=b-(after-a)*(1.f/6);
        path.AddBezier(a.x,a.y,c.x,c.y,d.x,d.y,b.x,b.y);
    }
}
inline void softNoodle(Graphics& g,int kind,unsigned seed,const Portions& p,float blend,float soyStain,BYTE alpha,NoodleFlex flex){
    constexpr int last=int(NoodleCurve{}.size())-1;
    const float span=noodleRestLength(kind);
    auto station=[&](int i){return (i-last/2)*span/last;};
    auto stained=[&](unsigned color){return riceTint(color,0xD2A16A,soyStain);};
    if(kind==riceNoodles){
        for(unsigned n=0;n<3;++n){
            const auto spine=noodleCurve(kind,seed*3+n,flex);
            for(int pass=0;pass<2;++pass){
                const auto& rail=thinNoodleArt->layers[2*n+pass];
                const float strandX=rail.commands[last/2].p[0];
                NoodleCurve points;
                for(int i=0;i<=last;++i){
                    const auto& vertex=rail.commands[i].p;
                    // Keep the strand's subpixel spacing separate from edits along its length.
                    const float offset=vertex[0]-(station(i)+strandX);
                    points[i]=spine[i]+kitchen::Vec{strandX+offset,vertex[1]};
                }
                GraphicsPath path;noodlePath(path,points);
                const auto color=pass?stained(rail.stroke):rail.stroke;
                Pen pen(rgb(foodTint(color,p,blend),BYTE(alpha*rail.strokeOpacity)),rail.width);
                pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
                g.DrawPath(&pen,&path);
            }
        }
    }else{
        const auto& band=wideNoodleArt->layers[0];
        const auto& gloss=wideNoodleArt->layers[1];
        const auto points=noodleCurve(kind,seed,flex);NoodleCurve left{},right{},shine{};
        for(int i=0;i<=last;++i){
            const auto tangent=points[std::min(last,i+1)]-points[std::max(0,i-1)];
            const auto along=tangent*(1.f/std::max(.01f,tangent.length()));
            const kitchen::Vec normal{-along.y,along.x};
            const float ripple=.84f+.16f*std::sin(i*.5f+seed*.7f);
            auto warp=[&](const svg_asset::Command& vertex){
                return points[i]+along*(vertex.p[0]-station(i))+normal*(vertex.p[1]*ripple);
            };
            left[i]=warp(band.commands[i]);
            right[last-i]=warp(band.commands[2*last+1-i]);
            shine[i]=warp(gloss.commands[i]);
        }
        GraphicsPath ribbon;noodlePath(ribbon,left);
        ribbon.AddLine(left.back().x,left.back().y,right.front().x,right.front().y);noodlePath(ribbon,right);
        ribbon.CloseFigure();SolidBrush fill(rgb(foodTint(stained(band.fill),p,blend),BYTE(alpha*band.fillOpacity)));
        Pen edge(rgb(foodTint(band.stroke,p,blend),BYTE(alpha*band.strokeOpacity)),band.width);edge.SetLineJoin(LineJoinRound);
        g.FillPath(&fill,&ribbon);g.DrawPath(&edge,&ribbon);
        GraphicsPath highlight;noodlePath(highlight,shine);
        Pen light(rgb(foodTint(gloss.stroke,p,blend),BYTE(alpha*gloss.strokeOpacity)),gloss.width);g.DrawPath(&light,&highlight);
    }
}
inline void stapleMorsel(Graphics& g,int kind,float x,float y,float size,float angle,const Portions& p,float blend,BYTE alpha=255,unsigned seed=0,NoodleFlex flex={}){
    ScopedGraphicsState state(g);
    g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    const float soyStain=p[soy]?std::min(.4f,float(std::log1p(double(p[soy])))*.11f):0;
    const unsigned ivory=riceTint(0xFFF0C9,0xD2A16A,soyStain);
    using svg_asset::compiled::find;
    static constexpr auto* grain=find("staples/rice");
    static constexpr auto* instant=find("staples/instant-noodles");
    static constexpr auto* cakes=find("staples/rice-cake");
    static constexpr auto* cakesFlat=find("staples/pancake");
    static_assert(grain && instant && cakes && cakesFlat,"staple SVG missing");
    if(kind==riceNoodles || kind==wideNoodles)softNoodle(g,kind,seed,p,blend,soyStain,alpha,flex);
    else if(const auto* base=kind==rice?grain:kind==instantNoodles?instant:kind==riceCake?cakes:kind==pancake?cakesFlat:nullptr){
        svg_asset::renderPaint(g,*base,alpha,[&](std::size_t i,unsigned c){
            if(kind==pancake && i>=2)return c; // toasted spots have a fixed palette
            if((kind==rice || kind==riceCake) && i==1)c=ivory;
            return foodTint(c,p,blend);
        });
    }
}
}
