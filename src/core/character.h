#pragma once
#include "svg_asset.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>

namespace character {
struct Point { float x=0,y=0; };
inline constexpr float armSpan=60.f;
struct Bounds { float left=0,top=0,right=384,bottom=422; };
inline void include(Bounds& b,Point p,float pad){
    b.left=std::min(b.left,p.x-pad);b.right=std::max(b.right,p.x+pad);
    b.top=std::min(b.top,p.y-pad);b.bottom=std::max(b.bottom,p.y+pad);
}
// Extrema of the projected cubic, including the effect of the pen. Its control
// handles can be far outside the ink, especially at an ear tip.
template<class Map>
inline void includePath(Bounds& bounds,const svg_asset::Layer& layer,Map map,float pad){
    Point last{},start{};
    for(std::size_t i=0;i<layer.count;++i){
        const auto& c=layer.commands[i];
        if(c.op==svg_asset::Op::close){last=start;continue;}
        const auto a=map(c.p[0],c.p[1]);
        if(c.op!=svg_asset::Op::cubic){
            include(bounds,a,pad);last=a;if(c.op==svg_asset::Op::move)start=a;
            continue;
        }
        const auto b=map(c.p[2],c.p[3]),end=map(c.p[4],c.p[5]);
        auto sample=[&](float t){
            if(t<=0||t>=1)return;
            const float u=1-t,aa=u*u*u,bb=3*u*u*t,cc=3*u*t*t,dd=t*t*t;
            include(bounds,{aa*last.x+bb*a.x+cc*b.x+dd*end.x,aa*last.y+bb*a.y+cc*b.y+dd*end.y},pad);
        };
        auto extrema=[&](float p,float q,float r,float s){
            float k=-p+3*q-3*r+s,l=2*(p-2*q+r),m=q-p;
            if(std::abs(k)<.00001f){if(std::abs(l)>.00001f)sample(-m/l);return;}
            const float disc=l*l-4*k*m;
            if(disc>=0){float v=std::sqrt(disc);sample((-l+v)/(2*k));sample((-l-v)/(2*k));}
        };
        extrema(last.x,a.x,b.x,end.x);extrema(last.y,a.y,b.y,end.y);
        include(bounds,end,pad);last=end;
    }
}
struct Pin { Point at,weight; };
// Registered head-space attachment at rest and when this ear faces the viewer at full yaw.
struct EarHighlight {
    Point rest{},turned{};
    Point position(float yaw)const{
        const float t=std::clamp(std::abs(yaw),0.f,1.f);
        return {rest.x+(turned.x-rest.x)*t,rest.y+(turned.y-rest.y)*t};
    }
};
inline constexpr std::array<std::string_view,2> highlightMarkers={"bind-ear-highlight-left","bind-ear-highlight-right"};
// Parts are paint/occlusion slots. Within a slot the artist owns SVG paint order.
enum Part { body,tailDetail,bodyDetail,bib,head,headDetail,foldL,foldR,
    rimL,irisL,pupilL,closedL,effortL,whiskersL,rimR,irisR,pupilR,closedR,effortR,whiskersR,
    armFillL,armInkL,wristL,armFillR,armInkR,wristR,partCount };
inline constexpr std::array<std::string_view,partCount> parts={
    "body-coat","tail-detail","body-detail","chest-patch","head-coat","head-detail","fold-left","fold-right",
    "rim-left","iris-left","pupil-left","closed-left","effort-left","whiskers-left",
    "rim-right","iris-right","pupil-right","closed-right","effort-right","whiskers-right",
    "arm-fill-left","arm-ink-left","wrist-left","arm-fill-right","arm-ink-right","wrist-right"};
enum Anchor { seat,face,eyeL,eyeR,earBaseL,earBaseR,earTipL,earTipR,shoulderL,shoulderR,anchorCount };
inline constexpr std::array<std::string_view,anchorCount> anchors={
    "bind-seat","bind-face","bind-eye-left","bind-eye-right","bind-ear-base-left","bind-ear-base-right",
    "bind-ear-tip-left","bind-ear-tip-right","bind-shoulder-left","bind-shoulder-right"};
struct Skin {
    std::string_view name;
    const svg_asset::Asset* paints[partCount]{};
    Point points[anchorCount]{};
    Point faceRadius{};
    Bounds window{};
    const Point* spine=nullptr; std::size_t spineSize=0;
    const Point* zone=nullptr; std::size_t zoneSize=0;
    const Pin* pins=nullptr; std::size_t pinCount=0;
    std::array<EarHighlight,2> earHighlights{};
};
inline bool inside(const Point* loop,std::size_t n,Point p){
    bool hit=false;
    for(std::size_t i=0,j=n-1;i<n;j=i++){
        const auto a=loop[i],b=loop[j];
        if((a.y>p.y)!=(b.y>p.y) && p.x<(b.x-a.x)*(p.y-a.y)/(b.y-a.y)+a.x)hit=!hit;
    }
    return hit;
}
// An independent centreline drives free outlines. Optional paint weights calibrate a particular pose.
inline Point tailWeight(const Skin& skin,Point p,bool tailOnly=false){
    if(!tailOnly && !inside(skin.zone,skin.zoneSize,p))return {};
    float nearest=1.e30f,length=0,along=0;
    for(std::size_t i=1;i<skin.spineSize;++i){
        auto a=skin.spine[i-1],b=skin.spine[i];
        const float dx=b.x-a.x,dy=b.y-a.y,l=std::hypot(dx,dy);
        if(l<.0001f)continue;
        const float t=std::clamp(((p.x-a.x)*dx+(p.y-a.y)*dy)/(l*l),0.f,1.f);
        const float x=p.x-a.x-t*dx,y=p.y-a.y-t*dy,d=x*x+y*y;
        if(d<nearest){nearest=d;along=length+t*l;}
        length+=l;
    }
    float u=std::clamp((along/std::max(length,.001f)-.10f)/.90f,0.f,1.f);
    u=u*u*(3-2*u);
    float sum=.0001f,wx=sum*u,wy=wx;
    for(std::size_t i=0;i<skin.pinCount;++i){
        const auto& pin=skin.pins[i];
        const float x=p.x-pin.at.x,y=p.y-pin.at.y,d=x*x+y*y;
        if(d<.000001f)return pin.weight;
        const float w=1.f/(d*d);sum+=w;wx+=w*pin.weight.x;wy+=w*pin.weight.y;
    }
    return {wx/sum,wy/sum};
}
}
