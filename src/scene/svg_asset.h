#pragma once
#include "core/svg_asset.h"
#include "drawing.h"
#include "catswok_steel_spatula.inc"
#include <iterator>

namespace svg_asset {
inline void render(drawing::Graphics& g,const Layer* layers,std::size_t count){
    using namespace drawing;
    auto paint=[](unsigned rgb){return Color(255,BYTE(rgb>>16),BYTE(rgb>>8),BYTE(rgb));};
    auto round=[](Pen& pen){
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
    };
    for(std::size_t i=0;i<count;++i){
        const auto& layer=layers[i];
        // A single open segment can use the backend's native primitive.
        if(layer.fill==none && layer.stroke!=none && layer.count==2 &&
           (layer.commands[1].op==Op::line || layer.commands[1].op==Op::cubic)){
            const auto& from=layer.commands[0].p;
            const auto& segment=layer.commands[1];
            const auto& p=segment.p;
            Pen pen(paint(layer.stroke),layer.width);
            round(pen);
            if(segment.op==Op::line)g.DrawLine(&pen,from[0],from[1],p[0],p[1]);
            else g.DrawBezier(&pen,PointF(from[0],from[1]),PointF(p[0],p[1]),PointF(p[2],p[3]),PointF(p[4],p[5]));
            continue;
        }
        GraphicsPath path;
        PointF current;
        for(std::size_t j=0;j<layer.count;++j){
            const auto& cmd=layer.commands[j];
            const auto& p=cmd.p;
            switch(cmd.op){
            case Op::move:current=PointF(p[0],p[1]);path.StartFigure();break;
            case Op::line:path.AddLine(current.X,current.Y,p[0],p[1]);current=PointF(p[0],p[1]);break;
            case Op::cubic:path.AddBezier(current.X,current.Y,p[0],p[1],p[2],p[3],p[4],p[5]);current=PointF(p[4],p[5]);break;
            case Op::close:path.CloseFigure();break;
            }
        }
        if(layer.fill!=none){SolidBrush brush(paint(layer.fill));g.FillPath(&brush,&path);}
        if(layer.stroke!=none){
            Pen pen(paint(layer.stroke),layer.width);
            round(pen);
            g.DrawPath(&pen,&path);
        }
    }
}
}
