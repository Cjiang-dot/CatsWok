#pragma once
#include "core/svg_asset.h"
#include "drawing.h"

#include <iterator>
#include <type_traits>

namespace svg_asset {
// Mapping authored points before drawing preserves stroke widths for
// animated deformation and projection, independently of the scene transform.
template<class Map>
inline void appendPath(drawing::GraphicsPath& path,const Layer& layer,Map map,bool newFigure=true,unsigned cubicSplits=0){
    using drawing::PointF;
    PointF current, source;
    for(std::size_t i=0;i<layer.count;++i){
        const auto& command=layer.commands[i];
        const auto& p=command.p;
        auto mapped=[&](PointF point,std::size_t control){
            if constexpr(std::is_invocable_v<Map,float,float,std::size_t,std::size_t>)return map(point.X,point.Y,i,control);
            else return map(point.X,point.Y);
        };
        auto at=[&](std::size_t j){return mapped({p[j],p[j+1]},j/2);};
        switch(command.op){
        case Op::move:source={p[0],p[1]};current=at(0);if(newFigure)path.StartFigure();break;
        case Op::line:{
            const auto to=at(0);
            path.AddLine(current.X,current.Y,to.X,to.Y);current=to;
            source={p[0],p[1]};
            break;
        }
        case Op::cubic:{
            // Split in SVG space before a non-linear warp moves the control points.
            const auto midpoint=[](PointF a,PointF b){return PointF{(a.X+b.X)*.5f,(a.Y+b.Y)*.5f};};
            auto add=[&](auto&& self,PointF from,PointF a,PointF b,PointF to,unsigned splits)->void {
                if(splits==0){
                    const auto c1=mapped(a,0),c2=mapped(b,1),end=mapped(to,2);
                    path.AddBezier(current.X,current.Y,c1.X,c1.Y,c2.X,c2.Y,end.X,end.Y);
                    current=end;
                    return;
                }
                const auto left=midpoint(from,a),middle=midpoint(a,b),right=midpoint(b,to);
                const auto leftInner=midpoint(left,middle),rightInner=midpoint(middle,right);
                const auto center=midpoint(leftInner,rightInner);
                self(self,from,left,leftInner,center,splits-1);
                self(self,center,rightInner,right,to,splits-1);
            };
            add(add,source,{p[0],p[1]},{p[2],p[3]},{p[4],p[5]},cubicSplits);
            source={p[4],p[5]};
            break;
        }
        case Op::close:path.CloseFigure();break;
        }
    }
}
inline void fillPath(drawing::Graphics& g,drawing::GraphicsPath& path,const Layer& layer){
    using namespace drawing;
    if(layer.fill==none)return;
    const unsigned rgb=layer.fill;
    SolidBrush b(Color(BYTE(255*layer.fillOpacity),BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb)));
    g.FillPath(&b,&path);
}
inline void strokeStyle(drawing::Pen& pen,const Layer& layer){
    using namespace drawing;
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(layer.miterJoin?LineJoinMiter:LineJoinRound);
}
inline void strokePath(drawing::Graphics& g,drawing::GraphicsPath& path,const Layer& layer,bool alternate=false){
    using namespace drawing;
    if(layer.stroke==none)return;
    const unsigned rgb=layer.strokeFor(alternate);
    Pen p(Color(BYTE(255*layer.strokeOpacity),BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb)),layer.width);
    strokeStyle(p,layer);
    g.DrawPath(&p,&path);
}
template<class Map>
inline void renderProjected(drawing::Graphics& g,const Asset& asset,Map map){
    using namespace drawing;
    for(std::size_t i=0;i<asset.count;++i){
        const auto& layer=asset.layers[i];
        GraphicsPath path;
        appendPath(path,layer,[&](float x,float y,std::size_t c,std::size_t v){return map(i,c,v,x,y);});
        fillPath(g,path,layer);strokePath(g,path,layer);
    }
}
struct LocalPoint {
    drawing::PointF operator()(float x,float y) const {return {x,y};}
};
// A pose maps path vertices and ellipse centers. Line weights and rivet sizes
// stay in drawing units; a graphics transform still scales the whole object.
template<class Palette,class Map=LocalPoint>
inline void renderPaint(drawing::Graphics& g,const Asset& asset,unsigned char alpha,Palette palette,Map at={},bool alternate=false){
    using namespace drawing;
    auto paint=[&](unsigned rgb,float opacity,bool fixed){
        return Color(BYTE((fixed?255:alpha)*opacity),BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));
    };
    for(std::size_t i=0;i<asset.count;++i){
        const auto& layer=asset.layers[i];
        auto fill=[&]{return paint(palette(i,layer.fillFor(alternate)),layer.fillOpacity,layer.fixedAlpha);};
        auto stroke=[&]{return paint(palette(i,layer.strokeFor(alternate)),layer.strokeOpacity,layer.fixedAlpha);};
        if(layer.ellipse[2]>0){
            const auto& p=layer.ellipse;
            SolidBrush brush(fill());
            const auto center=at(p[0],p[1]);
            g.FillEllipse(&brush,center.X-p[2],center.Y-p[3],2*p[2],2*p[3]);
            continue;
        }
        // A single open segment can use the backend's native primitive.
        if(layer.fill==none && layer.stroke!=none && layer.count==2 &&
           (layer.commands[1].op==Op::line || layer.commands[1].op==Op::cubic)){
            const auto& from=layer.commands[0].p;
            const auto& segment=layer.commands[1];
            const auto& p=segment.p;
            Pen pen(stroke(),layer.width);
            strokeStyle(pen,layer);
            const auto start=at(from[0],from[1]),endOrControl=at(p[0],p[1]);
            if(segment.op==Op::line)g.DrawLine(&pen,start.X,start.Y,endOrControl.X,endOrControl.Y);
            else g.DrawBezier(&pen,start,endOrControl,at(p[2],p[3]),at(p[4],p[5]));
            continue;
        }
        GraphicsPath path;
        appendPath(path,layer,at);
        if(layer.fill!=none){SolidBrush brush(fill());g.FillPath(&brush,&path);}
        if(layer.stroke!=none){
            Pen pen(stroke(),layer.width);
            strokeStyle(pen,layer);
            g.DrawPath(&pen,&path);
        }
    }
}
template<class Map=LocalPoint>
inline void render(drawing::Graphics& g,const Asset& asset,unsigned char alpha=255,Map at={},bool alternate=false){
    renderPaint(g,asset,alpha,[](std::size_t,unsigned color){return color;},at,alternate);
}
}
