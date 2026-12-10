#pragma once
#include "art_primitives.h"
#include "noodle_shape.h"
#include "catmesh_art.h"

namespace art {
inline unsigned riceTint(unsigned a,unsigned b,float t){
    unsigned result=0;
    for(unsigned shift:{0u,8u,16u}){
        float x=float((a>>shift)&255),y=float((b>>shift)&255);
        result|=unsigned(x+(y-x)*t)<<shift;
    }
    return result;
}

inline float lightStain(const PortionBag& p){
    float strength=0;for(int i=0;i<ingredientCount();++i)if(p[i]&&ingredient(i).lightTint)strength+=float(std::log1p(p[i]))*ingredient(i).strength;
    return std::min(.4f,strength);
}
inline unsigned foodTint(unsigned base,const PortionBag& p,float blend){
    const float cooked=.25f+.75f*std::clamp(blend/90.f,0.f,1.f);
    for(int i=0;i<ingredientCount();++i)if(p[i]){
        const auto& e=ingredient(i);if(!e.strength)continue;
        const float cap=e.wet==plugins::Wet::oil?.35f:.63f;
        base=riceTint(base,e.tint,std::min(cap,float(std::log1p(p[i]))*e.strength)*cooked);
    }
    return base;
}
inline void noodlePath(GraphicsPath& path,const NoodleCurve& points){
    for(int i=0;i<noodleSegments;++i){
        const auto a=points[i],b=points[i+1];
        const auto before=points[std::max(0,i-1)],after=points[std::min(noodleSegments,i+2)];
        const auto c=a+(b-before)*(1.f/6),d=b-(after-a)*(1.f/6);
        path.AddBezier(a.x,a.y,c.x,c.y,d.x,d.y,b.x,b.y);
    }
}
inline void softNoodle(Graphics& g,int kind,unsigned seed,const PortionBag& p,float blend,float soyStain,BYTE alpha,NoodleFlex flex){
    constexpr int last=noodleSegments;
    const auto& entry=staple(kind);
    const auto& rest=*entry.noodles;
    const float span=rest.length;
    auto station=[&](int i){return (i-last/2)*span/last;};
    auto stained=[&](unsigned color){return riceTint(color,0xD2A16A,soyStain);};
    if(thin(kind)){
        for(unsigned n=0;n<3;++n){
            const auto spine=noodleCurve(kind,seed*3+n,flex);
            for(int pass=0;pass<2;++pass){
                const auto& rail=entry.art.svg->layers[2*n+pass];
                const auto& vertices=rest.rails[2*n+pass];
                const float strandX=vertices[last/2].x;
                NoodleCurve points;
                for(int i=0;i<=last;++i){
                    const auto& vertex=vertices[i];
                    // Keep the strand's subpixel spacing separate from edits along its length.
                    const float offset=vertex.x-(station(i)+strandX);
                    points[i]=spine[i]+kitchen::Vec{strandX+offset,vertex.y};
                }
                GraphicsPath path;noodlePath(path,points);
                const auto color=pass?stained(rail.stroke):rail.stroke;
                Pen pen(rgb(foodTint(color,p,blend),BYTE(alpha*rail.strokeOpacity)),rail.width);
                pen.SetStartCap(LineCapRound);pen.SetEndCap(LineCapRound);
                g.DrawPath(&pen,&path);
            }
        }
    }else{
        const auto& band=entry.art.svg->layers[0];
        const auto& gloss=entry.art.svg->layers[1];
        const auto points=noodleCurve(kind,seed,flex);NoodleCurve left{},right{},shine{};
        for(int i=0;i<=last;++i){
            const auto tangent=points[std::min(last,i+1)]-points[std::max(0,i-1)];
            const auto along=tangent*(1.f/std::max(.01f,tangent.length()));
            const kitchen::Vec normal{-along.y,along.x};
            const float ripple=.84f+.16f*std::sin(i*.5f+seed*.7f);
            auto warp=[&](character::Point vertex){
                return points[i]+along*(vertex.x-station(i))+normal*(vertex.y*ripple);
            };
            left[i]=warp(rest.rails[0][i]);
            right[last-i]=warp(rest.rails[1][last-i]);
            shine[i]=warp(rest.rails[2][i]);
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
inline void stapleMorsel(Graphics& g,int kind,float x,float y,float size,float angle,const PortionBag& p,float blend,BYTE alpha=255,unsigned seed=0,NoodleFlex flex={},bool cooked=false){
    ScopedGraphicsState state(g);
    g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    const auto& entry=staple(kind);const float stain=lightStain(p);
    const auto& art=cooked&&entry.cookedArt?entry.cookedArt:entry.art;
    if(entry.base!=plugins::Base::rigid)softNoodle(g,kind,seed,p,blend,stain,alpha,flex);
    else if(art.svg)svg_asset::renderPaint(g,*art.svg,alpha,[&](std::size_t i,unsigned c){
        return entry.fixedSpots&&i>=2?c:foodTint(c,p,blend);
    });
    else image(g,art,alpha,9);
}
}
