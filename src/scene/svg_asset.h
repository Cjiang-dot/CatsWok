#pragma once
#include "core/svg_asset.h"
#include "drawing.h"
#include "catswok_svg_assets.inc"
#include <iterator>
#include <type_traits>

namespace svg_asset {
// Mapping authored points before drawing preserves stroke widths for
// animated deformation and projection, independently of the scene transform.
template<class Map>
inline void appendPath(drawing::GraphicsPath& path,const Layer& layer,Map map,bool newFigure=true){
    using drawing::PointF;
    PointF current;
    for(std::size_t i=0;i<layer.count;++i){
        const auto& command=layer.commands[i];
        const auto& p=command.p;
        auto at=[&](std::size_t j){
            if constexpr(std::is_invocable_v<Map,float,float,std::size_t,std::size_t>)return map(p[j],p[j+1],i,j/2);
            else return map(p[j],p[j+1]);
        };
        switch(command.op){
        case Op::move:current=at(0);if(newFigure)path.StartFigure();break;
        case Op::line:{
            const auto to=at(0);
            path.AddLine(current.X,current.Y,to.X,to.Y);current=to;
            break;
        }
        case Op::cubic:{
            const auto a=at(0),b=at(2),to=at(4);
            path.AddBezier(current.X,current.Y,a.X,a.Y,b.X,b.Y,to.X,to.Y);current=to;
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
inline void strokePath(drawing::Graphics& g,drawing::GraphicsPath& path,const Layer& layer){
    using namespace drawing;
    if(layer.stroke==none)return;
    const unsigned rgb=layer.stroke;
    Pen p(Color(BYTE(255*layer.strokeOpacity),BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb)),layer.width);
    p.SetStartCap(LineCapRound);p.SetEndCap(LineCapRound);p.SetLineJoin(LineJoinRound);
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
template<class Palette>
inline void renderPaint(drawing::Graphics& g,const Asset& asset,unsigned char alpha,Palette palette){
    using namespace drawing;
    auto paint=[&](unsigned rgb,float opacity,bool fixed){
        return Color(BYTE((fixed?255:alpha)*opacity),BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));
    };
    auto round=[](Pen& pen){
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
    };
    for(std::size_t i=0;i<asset.count;++i){
        const auto& layer=asset.layers[i];
        auto fill=[&]{return paint(palette(i,layer.fill),layer.fillOpacity,layer.fixedAlpha);};
        auto stroke=[&]{return paint(palette(i,layer.stroke),layer.strokeOpacity,layer.fixedAlpha);};
        if(layer.ellipse[2]>0){
            const auto& p=layer.ellipse;
            SolidBrush brush(fill());
            g.FillEllipse(&brush,p[0]-p[2],p[1]-p[3],2*p[2],2*p[3]);
            continue;
        }
        // A single open segment can use the backend's native primitive.
        if(layer.fill==none && layer.stroke!=none && layer.count==2 &&
           (layer.commands[1].op==Op::line || layer.commands[1].op==Op::cubic)){
            const auto& from=layer.commands[0].p;
            const auto& segment=layer.commands[1];
            const auto& p=segment.p;
            Pen pen(stroke(),layer.width);
            round(pen);
            if(segment.op==Op::line)g.DrawLine(&pen,from[0],from[1],p[0],p[1]);
            else g.DrawBezier(&pen,PointF(from[0],from[1]),PointF(p[0],p[1]),PointF(p[2],p[3]),PointF(p[4],p[5]));
            continue;
        }
        GraphicsPath path;
        appendPath(path,layer,[](float x,float y){return PointF(x,y);});
        if(layer.fill!=none){SolidBrush brush(fill());g.FillPath(&brush,&path);}
        if(layer.stroke!=none){
            Pen pen(stroke(),layer.width);
            round(pen);
            g.DrawPath(&pen,&path);
        }
    }
}
inline void render(drawing::Graphics& g,const Asset& asset,unsigned char alpha=255){
    renderPaint(g,asset,alpha,[](std::size_t,unsigned color){return color;});
}
}
