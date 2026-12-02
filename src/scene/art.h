#pragma once
#include "core/messages.h"

#include "drawing.h"
#include "svg_asset.h"
#include "core/head_projection.h"
#include "layout.h"
#include "noodle_shape.h"
#include "key_label.h"

namespace art {
using namespace drawing;
inline Color rgb(unsigned value, BYTE alpha = 255) {
    return Color(alpha, BYTE(value >> 16), BYTE(value >> 8), BYTE(value));
}

inline void oval(Graphics& g, unsigned c, float x, float y, float w, float h, BYTE alpha = 255) {
    SolidBrush brush(rgb(c, alpha));
    g.FillEllipse(&brush, x, y, w, h);
}

inline void roundBox(Graphics& g, unsigned c, float x, float y, float w, float h, float radius) {
    GraphicsPath path;
    float d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush brush(rgb(c));
    g.FillPath(&brush, &path);
}

inline void line(Graphics& g, unsigned c, float width, float x, float y, float x2, float y2, BYTE alpha=255) {
    Pen pen(rgb(c,alpha), width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawLine(&pen, x, y, x2, y2);
}

inline void curve(Graphics& g, unsigned c, float width, PointF a, PointF b, PointF d, PointF e) {
    Pen pen(rgb(c), width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawBezier(&pen, a, b, d, e);
}

constexpr unsigned ink = 0x181719;
constexpr unsigned fur = 0x1C181E, furOutline = 0x050405;
constexpr unsigned milk = 0xFFF9EC;
constexpr float iso = kitchen::kitchenIso;

inline void shape(Graphics& g, GraphicsPath& path, unsigned fill, unsigned stroke = ink, float weight = 4) {
    path.CloseFigure();
    SolidBrush brush(rgb(fill));
    g.FillPath(&brush, &path);
    if (weight > 0) {
        Pen pen(rgb(stroke), weight);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPath(&pen, &path);
    }
}

using Motion = kitchen::Motion;
inline constexpr float receiptDuration = 6.f;
#include "food_art.h"

inline constexpr float trayPieceScale(int id){return id==salt?1.63f:1.34f;}
inline float kitchenPieceScale(int id){
    // Soy is portioned by the 7.6-unit spoon bowl; its droplet sprite is 6.6 units wide.
    const float local=needsSpoon(id)?7.6f/6.6f:trayPieceScale(id);
    return trayScale(id)*local;
}

inline void morsel(Graphics& g,int kind,float x,float y,float size,float angle=0,BYTE alpha=255){
    auto state=g.Save();
    g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    switch(kind){
    case scallion:
        oval(g,0x34774D,-3,-2,6,4.5f,alpha);
        oval(g,0xC7DE8D,-1.5f,-1,3,2,alpha);break;
    case egg:
        line(g,0xD89836,4.2f,-3,1,2,-1,alpha);oval(g,0xFFDA67,-4,-3,5.6f,4.7f,alpha);
        oval(g,0xF8CC59,0,-1,4.6f,3.6f,alpha);line(g,0xFFF0A0,1,-2.6f,-1.9f,-.8f,-2.2f,alpha);break;
    case salt:
        oval(g,0xBDCED4,-1.5f,-1,3,2.6f,alpha);oval(g,0xFFFAEF,-1.4f,-1.5f,2.2f,2,alpha);break;
    case chilli:
        line(g,0xB43528,4,-3,0,2,-1,alpha);line(g,0xDA5037,2.4f,-5,1,-2,0,alpha);
        line(g,0x467244,1.8f,3,-2,5,-4,alpha);break;
    case soy:
        oval(g,0x674027,-3.3f,-2.4f,6.6f,4.8f,alpha);
        line(g,0xCA9361,.9f,-1.7f,-1,0,-1.4f,alpha);break;
    case cilantro:
        line(g,0x497344,1.5f,-3,4,1,-2,alpha);
        oval(g,0x579251,-4,-2,4.8f,3.4f,alpha);
        oval(g,0x3F8656,-1,-4,3.8f,5,alpha);oval(g,0x74A961,1,-2.5f,4,3,alpha);break;
    case sprouts:
        line(g,0xF4E8C3,2,-4,3,0,2,alpha);line(g,0xF4E8C3,2,0,2,3,-2,alpha);
        oval(g,0xEDBA51,1,-3.5f,4.8f,3.4f,alpha);break;
    case sausage:
        oval(g,0x903F39,-5.5f,-3.8f,11,7.6f,alpha);oval(g,0xC46551,-4.5f,-3,9,5.8f,alpha);
        oval(g,0xF7D6AD,-2.7f,-1.4f,2.2f,1.6f,alpha);oval(g,0xF7D6AD,1,0,1.6f,1.2f,alpha);break;
    default:ingredientShape(g,kind,alpha);break;
    }
    g.Restore(state);
}

inline void spoon(Graphics& g,float x,float y,float tilt,bool full,float scale=1.f,unsigned filling=0x69402A,int kind=-1){
    auto state=g.Save();g.TranslateTransform(x,y);g.RotateTransform(tilt);
    g.ScaleTransform(scale,scale);
    const float reach=kind==soy?18.f:(kind==darkSoy?11.f:14.f),wide=kind==oyster?6.f:5.f;
    const unsigned handle=kind==vinegar?0xF4EEE0:((kind==oyster || kind==soybeanPaste)?0xA78355:0xC3D3D1);
    line(g,0x47555A,3,0,0,11,-reach);line(g,handle,1.4f,0,0,11,-reach);
    const float bowlHeight=kind==soybeanPaste?8.f:6.f;
    oval(g,kind==vinegar?0xB6B0A3:(kind==soybeanPaste?0x8E6B43:0x405157),-wide,-bowlHeight*.45f,wide*2,bowlHeight);
    oval(g,full?filling:(kind==vinegar?0xFBF5E6:0xB7C9C9),-wide+.9f,-bowlHeight*.33f,wide*2-1.8f,bowlHeight*.67f);
    g.Restore(state);
}

inline void tray(Graphics& g,const TrayPlacement& placement,int id,bool selected,bool spoonInside=true,float nudge=0,int chance=80){
    auto state=g.Save();g.TranslateTransform(placement.center.x,placement.center.y);
    g.ScaleTransform(placement.mirrored?-placement.scale:placement.scale,placement.scale);
    // Long and short edges lie on opposite 30-degree axes.
    PointF hull[std::size(trayHull)];
    for(size_t i=0;i<std::size(trayHull);++i)hull[i]={trayHull[i].x,trayHull[i].y};
    const PointF corner{9,16.8f};
    PointF lip[]={hull[0],hull[1],hull[2],corner};
    PointF left[]={hull[0],corner,hull[4],hull[5]};
    PointF right[]={corner,hull[2],hull[3],hull[4]};
    auto panel=[&](PointF* pts,unsigned color,BYTE alpha){
        SolidBrush wash(rgb(color,alpha));
        g.FillPolygon(&wash,pts,4);
    };
    panel(lip,0xE2ECE4,183);
    if(catalog[id].price>=95){PointF cold[]={{-22,-3},{-9,-11},{22,7},{9,14}};SolidBrush ice(rgb(0xC4E6DE,110));g.FillPolygon(&ice,cold,4);}
    GraphicsPath edges;
    edges.AddPolygon(hull,int(std::size(hull)));
    auto contents=g.Save();
    g.SetClip(&edges,CombineModeIntersect);
    if(nudge)g.TranslateTransform(nudge*.7f,-nudge*.8f);
    if(isWet(id)){
        PointF liquid[]={{-21,-3},{-9,-10},{22,7},{9,13}};
        SolidBrush sauce(rgb(ingredientColors[id]));g.FillPolygon(&sauce,liquid,4);
        line(g,0xC49B70,1.1f,-13,-3,-8,-6);
        if(id==soybeanPaste || id==chiliOil || id==lard)
            for(int n=0;n<4;++n)morsel(g,id,-12.f+n*7,1.f+n*2,1.05f,n*31.f);
    } else {
        // Contents remain visible below the lip through the front plastic wall.
        PointF filling[]={{-23,-3},{-9,-11},{23,7},{9,15},{-22,0}};
        SolidBrush bed(rgb(ingredientColors[id],192));g.FillPolygon(&bed,filling,5);
        PointF side[]={{-22,0},{9,15},{23,7},{22,13},{9,21},{-21,6}};
        SolidBrush packed(rgb(ingredientColors[id],177));g.FillPolygon(&packed,side,6);
        // Irregular clusters leave enough room to read the shape of each ingredient.
        static constexpr kitchen::Vec pieces[]={{-12,-4},{0,1},{9,-5},{-5,5},{13,2},{-8,-6},{2,-6},{7,5}};
        const int count=(id==chilli || id==sausage)?5:8;
        for(int n=0;n<count;++n){
            auto p=pieces[n];
            float twist=id==egg?14.f+((n*17)%27):float((id*19+n*53)%115)-55.f;
            morsel(g,id,p.x-p.y,1+(p.x+p.y)*iso,trayPieceScale(id),twist);
        }
    }
    g.Restore(contents);
    panel(left,0xC9DBD7,117);panel(right,0xA8C4C2,133);
    line(g,0xFBFFFA,1.4f,-23,2.2f,4,17.8f,222);
    line(g,0xF5FFF6,1.2f,13,18.2f,22,13.f,217);
    PointF frontRim[]={hull[0],corner,hull[2]};
    edges.StartFigure();edges.AddLines(frontRim,3);
    edges.StartFigure();edges.AddLine(corner.X,corner.Y,hull[4].X,hull[4].Y);
    Pen outline(rgb(0x546669,225),1.6f);
    outline.SetLineJoin(LineJoinRound);
    g.DrawPath(&outline,&edges);
    if(needsSpoon(id) && spoonInside)spoon(g,3,3,-10,true,1,ingredientColors[id],id);
    if(id==soy || id==darkSoy || id==vinegar || id==oyster || id==soybeanPaste || id==chiliOil){
        const unsigned mark=id==soy?0x995740:(id==darkSoy?0x85712F:(id==vinegar?0x81516B:(id==oyster?0xAB7C45:(id==soybeanPaste?0xB4A15A:0xDB713D))));
        line(g,mark,1.8f,-23,5,-18,8);
    }
    if(catalog[id].price>=95){line(g,0xF2FFF5,1.2f,-17,-7,-14,-5);oval(g,0xF0FFFA,18,6,2,1.4f);}
    if(selected){
        oval(g,0x533E27,-5,12,8,8);oval(g,biasColor(chance),-3.7f,13.3f,5.4f,5.4f);
    }
    g.Restore(state);
}

// Rounded, tapered panels of the open foam tray, viewed from slightly above.
inline void foamPanel(GraphicsPath& p,float top,float bottom,float back,float front){
    p.AddLine(-back+6,top,back-6,top);
    p.AddBezier(back-6,top,back-2,top,back,top+1,back,top+4);
    p.AddLine(back,top+4,front,bottom-4);
    p.AddBezier(front,bottom-4,front,bottom-1,front-2,bottom,front-6,bottom);
    p.AddLine(front-6,bottom,-front+6,bottom);
    p.AddBezier(-front+6,bottom,-front+2,bottom,-front,bottom-1,-front,bottom-4);
    p.AddLine(-front,bottom-4,-back,top+4);
    p.AddBezier(-back,top+4,-back,top+1,-back+2,top,-back+6,top);
    p.CloseFigure();
}

using kitchen::sprinklePieces;
using kitchen::ToppingPile;

using kitchen::bottomRow;
struct DishHeap {
    float width,height,foot,phase;
    explicit DishHeap(long long count){
        const float volume=std::cbrt(float(std::clamp(count,0LL,static_cast<long long>(ToppingPile::capacity))));
        width=49+std::min(7.f,volume*.8f);
        foot=13+std::min(4.f,volume*.36f);
        height=21+std::min(35.f,volume*4.1f);
        phase=float(count%37)*.071f;
    }
    PointF point(int index,float fill=1) const {
        const float unit=std::fmod((index+.5f)*.4142135624f,1.f);
        const float r=std::sqrt(unit)*.96f,angle=index*2.399963f+phase;
        return {width*r*std::cos(angle),6+foot*r*std::sin(angle)-height*std::sqrt(1-r*r)*fill};
    }
    void outline(GraphicsPath& path) const {
        const float rise=std::hypot(foot,height);
        path.AddBezier(-width,6.f,-width,6-rise*.5523f,-width*.5523f,6-rise,0.f,6-rise);
        path.AddBezier(0.f,6-rise,width*.5523f,6-rise,width,6-rise*.5523f,width,6.f);
        path.AddBezier(width,6.f,width,6+foot*.5523f,width*.5523f,6+foot,0.f,6+foot);
        path.AddBezier(0.f,6+foot,-width*.5523f,6+foot,-width,6+foot*.5523f,-width,6.f);
        path.CloseFigure();
    }
};

inline unsigned riceTint(unsigned a,unsigned b,float t);

struct ServingPop {float x=1,y=1;};
inline ServingPop servingPop(float age){
    if(age<=0 || age>=.65f)return {};
    const float envelope=1-age/.65f;
    const float pulse=.28f*std::sin(age*26.f)*std::exp(-age*6.f)*envelope*envelope;
    return {1+pulse,1/(1+pulse)};
}

inline void servedDish(Graphics& g,const Portions* amounts,const ToppingPile* live=nullptr,unsigned staples=1,int albumToppings=11){
    constexpr unsigned edge=0x69695F;
    // The base tapers inward below the overhanging lip. The rounded
    // shoulders turn into the front wall rather than forming a second tray.
    GraphicsPath body;
    body.AddLine(-59.f,12.f,59.f,12.f);
    body.AddBezier(59.f,12.f,59.f,17.f,55.f,22.f,51.f,28.f);
    body.AddBezier(51.f,28.f,49.f,31.f,45.f,32.f,39.f,32.f);
    body.AddBezier(39.f,32.f,13.f,33.f,-14.f,33.f,-39.f,32.f);
    body.AddBezier(-39.f,32.f,-46.f,32.f,-49.f,30.f,-51.f,27.f);
    body.AddBezier(-51.f,27.f,-55.f,21.f,-59.f,16.f,-59.f,12.f);
    body.CloseFigure();
    SolidBrush wall(rgb(0xECEADD)),side(rgb(0xD2D1C3));
    g.FillPath(&wall,&body);
    auto wallState=g.Save();
    g.SetClip(&body,CombineModeIntersect);
    PointF rightSide[]={{51,13},{61,13},{61,34},{40,34}};
    g.FillPolygon(&side,rightSide,4);
    g.Restore(wallState);
    Pen silhouette(rgb(edge),1.8f);
    g.DrawPath(&silhouette,&body);

    GraphicsPath lip,well,floor;
    foamPanel(lip,-15,18,50,60);
    shape(g,lip,0xFFFEF5,edge,1.7f);
    foamPanel(well,-11,13,45,54);
    SolidBrush inside(rgb(0xD1D0C2));
    g.FillPath(&inside,&well);
    foamPanel(floor,-5,12,41,49);
    shape(g,floor,0xF0EEE3,edge,0);

    GraphicsPath tab;
    tab.AddLine(-9.f,17.f,9.f,17.f);
    tab.AddBezier(9.f,17.f,8.f,19.f,8.f,23.f,5.f,23.f);
    tab.AddLine(5.f,23.f,-5.f,23.f);
    tab.AddBezier(-5.f,23.f,-8.f,23.f,-8.f,19.f,-9.f,17.f);
    shape(g,tab,0xF8F7EB,0xB7B6A8,1.f);
    line(g,0xFFFDF4,1.1f,-43,29,-26,30);
    if(!amounts){
        ui_font::TextFont font(msg::unknownDishIcon.wide(),23,true);
        SolidBrush brush(rgb(0x777C70));g.DrawString(msg::unknownDishIcon.wide(),1,&font.font,PointF(-8,-13),&brush);
        return;
    }

    {
        const auto& p=*amounts;
        const bool seasoned=p[soy]>0 || p[darkSoy]>0 || p[soybeanPaste]>0 || p[oyster]>0;
        const auto first=live?bottomRow(live->count,ToppingPile::rows)*ToppingPile::perRow:0;
        const int liveCount=live?int(live->count-first):0;
        bool hasToppings=false;
        for(int k=0;k<ingredientCount;++k)if(kitchen::stacks(k) && p[k])hasToppings=true;
        const DishHeap heap(live?liveCount:(hasToppings?24:0));
        GraphicsPath mound;heap.outline(mound);
        const int baseStaple=staplePart(staples,0).kind;
        unsigned baseColor=baseStaple==pancake?0xD3AC6D:(baseStaple==instantNoodles?0xF2CD84:0xF4DBA2);
        shape(g,mound,foodTint(seasoned?riceTint(baseColor,0xD9AE78,.5f):baseColor,p,90),seasoned?0xB78C5C:0xD2B27B,1.3f);

        struct Item {PointF point;int kind,index;};
        constexpr int ricePieces=112;
        std::array<Item,ricePieces+ToppingPile::capacity> items{};
        size_t count=0;
        for(int i=0;i<ricePieces;++i){
            const float fill=i%3?1.f:.55f+.45f*float((i*13)%31)/30;
            items[count++]={heap.point(i+ToppingPile::capacity+31,fill),-1,i};
        }
        if(live){
            for(int i=0;i<liveCount;++i){
                const float fill=.30f+.70f*float((i*37+19)%101)/100;
                items[count++]={heap.point(i,fill),live->kind(first+i),i};
            }
        }else{
            // Album portions retain their recorded proportions on the same dome.
            Portions drawn{};
            for(int i=0;i<std::clamp(albumToppings,0,96);++i){
                int kind=-1;
                for(int k=0;k<ingredientCount;++k){
                    if(!kitchen::stacks(k) || !p[k])continue;
                    if(kind<0 || 1LL*p[k]*(2*drawn[kind]+1)>1LL*p[kind]*(2*drawn[k]+1))kind=k;
                }
                if(kind<0)break;
                ++drawn[kind];
                items[count++]={heap.point(i),kind,i};
            }
        }
        // A simple 2D drawing order keeps the lower pieces at the front.
        std::stable_sort(items.begin(),items.begin()+count,[&](const Item& a,const Item& b){
            return a.point.Y<b.point.Y;
        });
        for(size_t i=0;i<count;++i){
            const auto& item=items[i];const auto at=item.point;
            if(item.kind>=0){
                const float angle=float((item.index*37+item.kind*11)%105)-52;
                morsel(g,item.kind,at.X,at.Y,kitchenPieceScale(item.kind)*1.12f,angle);
            }else{
                const auto part=staplePart(staples,item.index);
                if(!stapleVisible(part))continue;
                if(part.kind!=rice){
                    stapleMorsel(g,part.kind,at.X,at.Y,.93f,float((item.index*37)%160)-80,p,90,255,item.index);continue;
                }
                const float dx=1.6f+float(item.index%3)*.28f,dy=std::sin(item.index*1.7f)*1.35f;
                line(g,seasoned?0xBA905F:0xDEC38B,3.f,at.X-dx,at.Y-dy+.5f,at.X+dx,at.Y+dy+.5f);
                line(g,foodTint(seasoned?0xEBD09D:0xFFF0C9,p,90),2.4f,at.X-dx,at.Y-dy,at.X+dx,at.Y+dy);
            }
        }
    }
    // The low front pieces sit behind the foam rim and its thick front wall.
    auto front=g.Save();g.SetClip(RectF(-66,12,132,25),CombineModeIntersect);
    g.FillPath(&wall,&body);
    auto frontSide=g.Save();g.SetClip(&body,CombineModeIntersect);
    g.FillPolygon(&side,rightSide,4);g.Restore(frontSide);
    g.DrawPath(&silhouette,&body);
    SolidBrush foam(rgb(0xFFFEF5));g.FillPath(&foam,&lip);
    Pen rim(rgb(edge),1.7f);g.DrawPath(&rim,&lip);
    shape(g,tab,0xF8F7EB,0xB7B6A8,1.f);
    g.Restore(front);
}

inline void servingCounts(Graphics& g,const Portions& p){
    SolidBrush inkText(rgb(0xFFF7E8));
    int row=0;
    for(int k=0;k<ingredientCount;++k){
        if(!p[k])continue;
        // Salt is counted by pinch and soy by spoon. Solid toppings use the
        // number of individual pieces in the original sprinkle animation.
        long long count=static_cast<long long>(p[k])*((isPowder(k) || isWet(k))?1:sprinklePieces(k));
        const auto label=isPowder(k)?msg::pinchCount.format(count):(isWet(k)?msg::spoonCount.format(count):msg::servingCount.format(count));
        ui_font::TextFont font(label,12,true);
        float w=std::min(116.f,24.f+9.f*label.size());
        float x=row<4?66.f:-66.f-w,y=-24.f+(row%4)*20.f;
        roundBox(g,0x504238,x,y,w,18,6);
        morsel(g,k,x+10,y+9,1.2f);
        g.DrawString(label.c_str(),-1,&font.font,PointF(x+17,y-1),&inkText);
        ++row;
    }
}

struct Bowl {
    float rimHeight,bottomX,bottomY;
    explicit Bowl(const Motion& m):rimHeight(m.rimHeight()),
        bottomX(190.f),bottomY(256.f) {}

    // One radial line in the wok's frame. At radius 1 it crosses the back-left
    // rim; at 0 it reaches the central well, slightly below the rim plane.
    PointF handlePoint(float radius) const {
        constexpr float rimRadius=81.f;
        constexpr float side=.9f, back=.4358899f;
        const float sinPitch=rimHeight/rimRadius;
        const float wellDepth=22.f*std::sqrt(1.f-sinPitch*sinPitch);
        return {190.f-radius*side*rimRadius,
                218.f+(1.f-radius)*wellDepth-radius*back*rimHeight};
    }

    void rim(GraphicsPath& path) const {
        float h=rimHeight;
        path.AddBezier(109.f,218.f,109.f,218-h*.5523f,145.25f,218-h,190.f,218-h);
        path.AddBezier(190.f,218-h,234.75f,218-h,271.f,218-h*.5523f,271.f,218.f);
        front(path);
        path.CloseFigure();
    }
    void front(GraphicsPath& path) const {
        float h=rimHeight;
        path.AddBezier(271.f,218.f,271.f,218+h*.5523f,234.75f,218+h,190.f,218+h);
        path.AddBezier(190.f,218+h,145.25f,218+h,109.f,218+h*.5523f,109.f,218.f);
    }
};

inline void wokInterior(Graphics& g,const Bowl& bowl,int appearance) {
    const bool cream=appearance==1,aged=appearance==2;
    const auto end=bowl.handlePoint(1.70f), collar=bowl.handlePoint(1.18f), socket=bowl.handlePoint(1.f);
    line(g,ink,12,collar.X,collar.Y,socket.X,socket.Y);
    line(g,0x8A9699,6,collar.X,collar.Y,socket.X,socket.Y);
    line(g,ink,16,end.X,end.Y,collar.X,collar.Y);
    line(g,0xCE9764,10,end.X,end.Y,collar.X,collar.Y);
    GraphicsPath rim;bowl.rim(rim);
    float back=218-bowl.rimHeight;
    SolidBrush wall(rgb(aged?0x41484A:(cream?0xBEA483:0x788A91)));
    g.FillPath(&wall,&rim);
    // Continuous washes share the front rim; no tiled brush or moving clip.
    const float h=bowl.rimHeight, cx=bowl.bottomX;
    GraphicsPath shade;
    bowl.front(shade);
    shade.AddBezier(109.f,218.f,118.f,218-h*.60f,cx-30,218-h*.64f,cx,218-h*.64f);
    shade.AddBezier(cx,218-h*.64f,cx+40,218-h*.64f,264.f,218-h*.35f,271.f,218.f);
    shape(g,shade,aged?0x2C3537:(cream?0xA48A70:0x596D77),ink,0);
    GraphicsPath well;
    bowl.front(well);
    well.AddBezier(109.f,218.f,123.f,218+h*.25f,cx-26,218-h*.11f,cx,218-h*.11f);
    well.AddBezier(cx,218-h*.11f,cx+38,218-h*.11f,258.f,218+h*.18f,271.f,218.f);
    shape(g,well,aged?0x20292B:(cream?0x8B7461:0x495B65),ink,0);
    curve(g,cream?0xE7CCAB:0xB2C0BF,2.3f,{131,back+18},{141,back+10},{154,back+8},{164,back+7});
    curve(g,cream?0xAD9379:0x61757C,2.f,{bowl.bottomX-47,bowl.bottomY-14},
          {bowl.bottomX-42,bowl.bottomY-21},{bowl.bottomX-30,bowl.bottomY-24},{bowl.bottomX-20,bowl.bottomY-25});

    Pen border(rgb(ink),4);g.DrawPath(&border,&rim);
    // Lap the metal fitting over the rim so the joint remains visible at every pitch.
    const auto neck=bowl.handlePoint(1.06f), tab=bowl.handlePoint(.94f), pin=bowl.handlePoint(.965f);
    line(g,ink,9,neck.X,neck.Y,tab.X,tab.Y);
    line(g,cream?0xAC9C89:0x869499,5.5f,neck.X,neck.Y,tab.X,tab.Y);
    oval(g,0xE0E2D7,pin.X-1.4f,pin.Y-1.4f,2.8f,2.8f);
    if(aged){curve(g,ink,7,{265,207},{284,191},{286,220},{268,229});curve(g,0x777566,2,{269,207},{280,199},{282,216},{272,223});}
}

inline void wokFront(Graphics& g,const Bowl& bowl,int appearance) {
    const bool cream=appearance==1,aged=appearance==2;
    GraphicsPath shell;
    bowl.front(shell);
    const float keel=bowl.bottomY+29;
    shell.AddBezier(109.f,218.f,111.f,251.f,bowl.bottomX-44,keel,bowl.bottomX,keel);
    shell.AddBezier(bowl.bottomX,keel,bowl.bottomX+44,keel,269.f,251.f,271.f,218.f);
    shape(g,shell,aged?0x353C3D:(cream?0xD9B785:0x596A75),ink,3.6f);
    GraphicsPath lip;bowl.front(lip);
    Pen rolled(rgb(cream?0xF3DBAE:0xBBC5C5),3.2f);
    g.DrawPath(&rolled,&lip);
    curve(g,cream?0xF6DCAF:0x93A3A9,2.4f,{bowl.bottomX+10,keel-5},
          {bowl.bottomX+21,keel-6},{bowl.bottomX+32,keel-10},{bowl.bottomX+39,keel-15});
}

inline PointF grainPoint(const Motion& m,const kitchen::Grain& g){
    auto p=m.project(g);return {p.x,p.y};
}

inline const kitchen::Grain& toppingGrain(const Motion& m,long long i){
    if(auto* g=m.toppingParticle(i))return *g;
    return m.grains[(i*37+11)%48];
}
inline PointF wokToppingPoint(const Motion& m,long long i,long long bottom){
    auto p=m.toppingPosition(i,bottom);return {p.x,p.y};
}
inline unsigned riceTint(unsigned a,unsigned b,float t){
    unsigned result=0;
    for(unsigned shift:{0u,8u,16u}){
        float x=float((a>>shift)&255),y=float((b>>shift)&255);
        result|=unsigned(x+(y-x)*t)<<shift;
    }
    return result;
}

enum class FoodLayer { inWok, exposed, inAir };
inline FoodLayer foodLayer(const kitchen::Grain& grain){
    using kitchen::GrainPhase;
    return grain.phase==GrainPhase::airborne || grain.phase==GrainPhase::spilling
        ? FoodLayer::inAir : FoodLayer::inWok;
}

inline void rice(Graphics& g,const Motion& m,const Game& game,FoodLayer layer,const NoodleVisuals* noodles=nullptr){
    const float blend=game.blend/90.f;
    const auto bottom=bottomRow(m.landedPieces,36);
    const auto first=std::max(bottom*ToppingPile::perRow,m.toppings.count-ToppingPile::capacity);
    const auto pose=m.wokPose();
    const float sn=-std::sin(pose.angle),cs=std::cos(pose.angle);
    auto projectedLayer=[&](PointF p,FoodLayer phase){
        if(phase==FoodLayer::inAir)return phase;
        const float dx=p.X-pose.center.x,dy=p.Y-pose.center.y;
        // Keep the food at the front lip inside the wok. Taller parts of a
        // full pile project in front of both arms, including its lower flanks.
        const float nx=(cs*dx-sn*dy)/81.f;
        const float front=m.rimHeight()*std::sqrt(std::max(0.f,1.f-nx*nx));
        const float fill=std::clamp((m.landedPieces-48.f)/100.f,0.f,1.f);
        return sn*dx+cs*dy<fill*(front-9.f) ? FoodLayer::exposed : FoodLayer::inWok;
    };
    auto drawGrain=[&](int i,PointF p,FoodLayer phase,float opacity){
        const auto& grain=m.grains[i];
        if(opacity<=0 || projectedLayer(p,phase)!=layer)return;
        const auto part=staplePart(game.potStaples,i);
        if(!stapleVisible(part))return;
        if(part.kind!=::rice){
            const auto flex=noodles?noodles->local(i,grain.angle):NoodleFlex{};
            stapleMorsel(g,part.kind,p.X,p.Y,1,grain.angle*57.3f,m.visible,game.blend,BYTE(255*opacity),i,flex);return;
        }
        float dx=std::cos(grain.angle)*(1.7f+grain.variation),dy=std::sin(grain.angle)*1.65f;
        unsigned base=i%3?0xFFE6B7:0xFFF2D4;
        float stain=m.visible[soy]?std::max(blend*.88f,(1-blend)*std::max(0.f,1-(grain.home-kitchen::Vec{5,0}).length()/18.f)):0;
        unsigned color=foodTint(riceTint(base,i%3?0xD7AB78:0xEDD0A1,stain),m.visible,game.blend);
        line(g,0xC39764,3.3f,p.X-dx,p.Y-dy+.6f,p.X+dx,p.Y+dy+.6f,BYTE(255*opacity));
        line(g,color,2.6f,p.X-dx,p.Y-dy,p.X+dx,p.Y+dy,BYTE(255*opacity));
    };
    struct Item {const kitchen::Grain* grain;int kind,index;PointF at;};
    std::array<Item,kitchen::grainCount+ToppingPile::capacity> items{};
    size_t n=0;
    for(int i=0;i<kitchen::grainCount;++i)items[n++]={&m.grains[i],-1,i,grainPoint(m,m.grains[i])};
    for(auto i=first;i<m.landedPieces;++i)
        if(auto* g=m.toppingParticle(i))items[n++]={g,m.toppings.kind(i),0,grainPoint(m,*g)};
    // Screen-space ordering restores the flat illustration; there is no
    // independent depth ordering between the staple and extra ingredients.
    std::stable_sort(items.begin(),items.begin()+n,[&](const Item& a,const Item& b){
        return a.at.Y<b.at.Y;
    });
    for(size_t i=0;i<n;++i){
        const auto& item=items[i];const auto& grain=*item.grain;
        auto p=item.at;
        if(item.kind<0)drawGrain(item.index,p,foodLayer(grain),grain.opacity);
        else if(grain.opacity>0 && projectedLayer(p,foodLayer(grain))==layer)
            morsel(g,item.kind,p.X,p.Y,kitchenPieceScale(item.kind),m.drawingAngle(grain)*57.3f,BYTE(255*grain.opacity));
    }
    for(int sauce=0;sauce<ingredientCount;++sauce)if(isWet(sauce) && m.visible[sauce]){
        const float fresh=std::clamp(float(1-(m.now-m.landedAt[sauce])/1.3),0.f,1.f);
        float wet=std::max(1-blend,fresh*.8f);
        if(sauce==soybeanPaste || sauce==oyster)wet=std::max(wet,.14f);
        if(sauce==vinegar)wet*=.65f;
        std::array<PointF,7> beads{};std::array<float,7> opacity{};PointF center{};
        for(int j=0;j<7;++j){
            const auto& carrier=m.grains[5+j*3];beads[j]=grainPoint(m,carrier);
            if(projectedLayer(beads[j],foodLayer(carrier))==layer)opacity[j]=carrier.opacity;
            center.X+=beads[j].X/7;center.Y+=beads[j].Y/7;
        }
        if(wet<=.04f)continue;
        const float volume=std::min(3.f,1.f+.30f*std::log(float(m.visible[sauce])));
        const float size=kitchenPieceScale(sauce)*wet*volume;
        unsigned color=sauce==soy?0x805236:ingredientColors[sauce];
        float melt=0;
        if(sauce==lard){
            melt=std::clamp(std::max(blend,float(m.now-m.landedAt[sauce])/2.8f),0.f,1.f);
            color=riceTint(0xFFFBE9,0xE8CD83,melt);
        }
        for(int j=0;j<7;++j){
            const auto& carrier=m.grains[5+j*3];
            const float spread=.24f+.76f*std::clamp((carrier.z-m.surface(carrier.pos)-carrier.layer)/35.f,0.f,1.f);
            beads[j].X=center.X+5+(beads[j].X-center.X)*spread+(sauce==soy?0:float(sauce%3-1)*4);
            beads[j].Y=center.Y+(beads[j].Y-center.Y)*spread;
        }
        const float transparency=sauce==lard?1-.70f*melt:1;
        for(int a=0;a<7;++a)for(int b=0;b<a;++b){
            const float distance=std::hypot(beads[a].X-beads[b].X,beads[a].Y-beads[b].Y);
            const float alpha=std::min(opacity[a],opacity[b])*transparency;
            if(distance<9*size && alpha>0)line(g,color,5.5f*size-distance*.38f,beads[a].X,beads[a].Y,beads[b].X,beads[b].Y,BYTE(255*alpha));
        }
        for(int j=0;j<7;++j)if(opacity[j]>0){
            const auto at=beads[j];
            if(sauce==soybeanPaste || sauce==chiliOil)
                morsel(g,sauce,at.X,at.Y,size*.85f,0,BYTE(255*opacity[j]));
            else oval(g,color,at.X-3.3f*size,at.Y-2.4f*size,6.6f*size,4.8f*size,BYTE(255*opacity[j]*transparency));
        }
        if(opacity[0]>0)line(g,0xD6B683,size,beads[0].X-size,beads[0].Y-size,beads[0].X+size,beads[0].Y-size,BYTE(200*opacity[0]));
    }
    for(const auto& burst:m.rain){
        float fade=float(1-(m.now-burst.start-.30)/1.6);
        if(!isPowder(burst.variety) || !burst.landed || burst.forBox || fade<=0)continue;
        for(int j=0;j<sprinklePieces(burst.variety);++j){
            auto i=burst.firstPiece+j;
            const auto& grain=toppingGrain(m,i);
            auto p=wokToppingPoint(m,i,bottom);
            if(projectedLayer(p,foodLayer(grain))!=layer || grain.opacity<=0)continue;
            morsel(g,burst.variety,p.X,p.Y,kitchenPieceScale(burst.variety),grain.angle*57.3f,BYTE(255*grain.opacity*std::min(1.f,fade)));
        }
    }
}

inline void spatula(Graphics& g,int appearance) {
    if(appearance!=1 && appearance!=2){
        constexpr auto& layers=svg_asset::steel_spatula::layers;
        svg_asset::render(g,layers,std::size(layers));
        return;
    }
    const bool wood=appearance==1,wide=appearance==2;
    const auto state=g.Save();if(wide)g.ScaleTransform(1.18f,1.f);
    // A bent steel shank opens into the shoulders of a Chinese wok spatula.
    line(g,ink,7,-8,9,-29,27);
    line(g,0xB4BFC0,3.5f,-8,9,-29,27);
    line(g,ink,10,11,-13,-12,12);
    line(g,wide?0x76513D:0xD5AB7B,5.5f,11,-13,-12,12);
    GraphicsPath blade;
    blade.AddBezier(-28,22,-33,21,-39,18,-44,22);
    blade.AddLine(-44,22,-59,36);
    blade.AddBezier(-59,36,-60,38,-59,39,-57,40);
    blade.AddLine(-57,40,-25,49);
    blade.AddBezier(-25,49,-23,50,-22,49,-21,47);
    blade.AddLine(-21,47,-15,32);
    blade.AddBezier(-15,32,-13,26,-20,24,-25,23);
    shape(g,blade,wide?0x8D9996:0xCF985E,ink,3);
    if(wood)curve(g,0xA67244,1.5f,{-43,29},{-37,27},{-34,35},{-28,33});
    line(g,wood?0xEBD5A0:0xF2F3E8,2.1f,-54,36,-25,44);
    curve(g,0x91A0A3,2,{-39,24},{-37,25},{-31,26},{-27,26});
    g.Restore(state);
}

// Project a rounded skull. Its visible outline is a tangent to the volume,
// while eyes and whiskers are fixed landmarks on the front surface.
struct HeadSurface : kitchen::HeadProjection<PointF> {
    using HeadProjection::HeadProjection;
    void outline(GraphicsPath& path) const {
        auto p=[this](float x,float y){return rim(x,y);};
        // Follow both ears and cheeks in one contour. The shallow arc between
        // the ear roots is the crown, the long nearly level edge is the chin.
        path.AddBezier(p(121,87),p(120,62),p(122,32),p(132,18.8f));
        path.AddBezier(p(132,18.8f),p(142,5.5f),p(159,32.3f),p(175.8f,63.1f));
        path.AddBezier(p(175.8f,63.1f),p(185.8f,60.6f),p(195.7f,60.6f),p(206.4f,63.1f));
        path.AddBezier(p(206.4f,63.1f),p(222.6f,32.6f),p(240,5.5f),p(250.2f,18.8f));
        path.AddBezier(p(250.2f,18.8f),p(259.4f,32),p(262.2f,61.7f),p(261,87));
        path.AddBezier(p(261,87),p(271,100),p(274.8f,118.7f),p(269.7f,135.8f));
        path.AddBezier(p(269.7f,135.8f),p(265.5f,151.2f),p(253.5f,158.6f),p(235,160));
        path.AddBezier(p(235,160),p(211,161.9f),p(171,161.9f),p(147.1f,160));
        path.AddBezier(p(147.1f,160),p(128.5f,158.6f),p(116.4f,151.2f),p(112.3f,135.8f));
        path.AddBezier(p(112.3f,135.8f),p(107.2f,118.7f),p(111,100),p(121,87));
        path.CloseFigure();
    }
};

inline void eye(Graphics& g, const HeadSurface& head, int side, bool paused) {
    const auto& p=head.pose;
    const float hunt=std::clamp(p.hunt.value,0.f,1.f);
    const float lid=paused ? 1.f : p.closure;
    const float x=side*36.f;
    if(head.straining && !paused){
        auto outer=head.surface(x+side*12,eyeY-9),tip=head.surface(x-side*12,eyeY);
        auto lower=head.surface(x+side*12,eyeY+9);
        line(g,0xFFE1A5,4,outer.X,outer.Y,tip.X,tip.Y);
        line(g,0xFFE1A5,4,tip.X,tip.Y,lower.X,lower.Y);
        return;
    }
    if (lid>.94f) {
        curve(g,0x797478,2.2f,head.surface(x-17,eyeY),head.surface(x-8,eyeY+5),
              head.surface(x+8,eyeY+5),head.surface(x+17,eyeY));
    } else {
        static const auto circle=[] {
            std::array<PointF,64> points;
            for (size_t i=0;i<points.size();++i) {
                float angle=float(i)*6.2831853f/points.size();
                points[i]={std::cos(angle),std::sin(angle)};
            }
            return points;
        }();
        auto disk=[&](unsigned color,float px,float py,float radius) {
            std::array<PointF,circle.size()> points;
            for (size_t i=0;i<points.size();++i)
                points[i]=head.surface(x+px+radius*circle[i].X,
                    eyeY+(py+radius*circle[i].Y)*(1.f-lid*.94f));
            SolidBrush brush(rgb(color));
            g.FillPolygon(&brush,points.data(),int(points.size()));
        };
        disk(furOutline,0,0,24.7f);
        disk(0xFBC019,0,0,22.7f);
        const float radius=17.7f+hunt*1.7f;
        const float px=p.eyesX.value*(3.4f-hunt), py=p.eyesY.value*(2.6f-hunt);
        disk(0x060407,px,py,radius);
    }
}

inline void seatedBody(GraphicsPath& body, const kitchen::CatPose& p) {
    // Sloping shoulders, haunches and curled tail share an unbroken outline.
    const float wag=std::sin(p.tailPhase)*(7.f+p.hunt.value*3.f);
    const float lift=std::sin(p.tailPhase*1.3f)*(4.f+p.hunt.value*2.f);
    body.AddBezier(152,152,141,163,141,188,138,210);
    body.AddBezier(138,210,119,226,114,258,132,274);
    body.AddBezier(132,274,130,285,142,286,151,283);
    body.AddBezier(151,283,155,290,180,291,188,281);
    body.AddBezier(188,281,195,291,220,290,225,283);
    body.AddBezier(225,283,235,286,244,283,246,275);
    body.AddBezier(246.f,275.f,270.f,271.f,290.f+wag*.3f,249.f,290.f+wag*.5f,228.f);
    body.AddBezier(290.f+wag*.5f,228.f,292.f+wag,210.f+lift,287.f+wag,192.f+lift,271.f+wag,191.f+lift);
    body.AddBezier(271.f+wag,191.f+lift,261.f+wag,190.f+lift,255.f+wag,201.f+lift,262.f+wag*.8f,210.f);
    body.AddBezier(262.f+wag*.8f,210.f,272.f+wag*.5f,221.f,268.f+wag*.3f,244.f,252.f,255.f);
    body.AddBezier(252,255,257,236,253,222,241,210);
    body.AddBezier(241,210,239,189,242,166,230,152);
    body.AddBezier(230,152,218,140,165,140,152,152);
}

inline void cat(Graphics& g, bool orange, bool paused,
                const HeadSurface& head, GraphicsPath& face) {
    const unsigned coat=orange ? 0xD79968 : fur;
    GraphicsPath body;
    seatedBody(body,head.pose);
    shape(g,body,coat,furOutline,2.1f);
    if (orange) {
        GraphicsPath bib;
        bib.AddBezier(151,154,151,171,166,184,173,199);
        bib.AddBezier(173,199,182,217,199,217,209,199);
        bib.AddBezier(209,199,216,184,231,168,231,154);
        shape(g,bib,milk,ink,0);
    }
    SolidBrush headCoat(rgb(coat));
    g.FillPath(&headCoat,&face);
    // Only ink the exposed silhouette as the chin moves across the shoulders.
    const auto silhouette=g.Save();
    g.SetClip(&body,CombineModeExclude);
    Pen contour(rgb(furOutline),2.1f);
    contour.SetLineJoin(LineJoinRound);
    g.DrawPath(&contour,&face);
    g.Restore(silhouette);
    const auto features=g.Save();
    g.SetClip(&face,CombineModeIntersect);
    // The near ear reveals a slim inner plane as its cup turns towards us.
    const int nearSide=head.sy>0 ? -1 : 1;
    auto ear=[&](float u,float y){return head.rim(faceX+nearSide*u,y);};
    GraphicsPath fold;
    fold.AddBezier(ear(60,30),ear(66,39),ear(66,60),ear(66,76));
    fold.AddBezier(ear(66,76),ear(62,67),ear(51,57),ear(47,55));
    fold.AddBezier(ear(47,55),ear(51,47),ear(55,34),ear(60,30));
    SolidBrush earShade(rgb(orange ? 0x956455 : 0x50444D,BYTE(145*std::abs(head.sy))));
    g.FillPath(&earShade,&fold);
    for (int side : {-1,1}) {
        eye(g,head,side,paused);
        // Three short white strokes fan across each cheek below the eye ring.
        for (int i=0;i<3;++i) {
            const float ax=side*(50.9f-i*.65f), bx=side*(65.8f-i*2.1f);
            const float ay=140.8f+i*4.8f, by=137.f+i*7.1f;
            curve(g,0xF5F4F3,2.1f,head.surface(ax,ay),
                  head.surface((2*ax+bx)/3,(2*ay+by)/3),
                  head.surface((ax+2*bx)/3,(ay+2*by)/3),head.surface(bx,by));
        }
    }
    g.Restore(features);
}

inline void pumpkin(Graphics& g,const HeadSurface& h){
    const auto seated=g.Save();
    g.TranslateTransform(-8*h.sr,8*h.cr);
    // The silhouette is round in plan; its sewn ribs turn with the head.
    auto dome=[&](float a,float lat){
        float r=std::cos(lat);
        return h.project(73*r*std::sin(a),73-48*std::sin(lat),49*r*std::cos(a));
    };
    auto p=[&](float x,float y,float depth){
        // Coordinates in the horizontal view plane, for the tangent outline.
        return h.project(x*h.cy-depth*h.sy,y,x*h.sy+depth*h.cy);
    };
    GraphicsPath cap;
    cap.AddBezier(p(-73,72,0),p(-76,52,3),p(-60,20,0),p(-22,24,0));
    cap.AddBezier(p(-22,24,0),p(-9,17,1),p(10,18,1),p(22,24,0));
    cap.AddBezier(p(22,24,0),p(56,21,0),p(75,47,2),p(73,72,0));
    cap.AddBezier(p(73,72,0),p(55,85,45),p(-52,85,45),p(-73,72,0));
    shape(g,cap,0xEBA05B,furOutline,0);
    auto clipped=g.Save();g.SetClip(&cap,CombineModeIntersect);
    for(int i=-1;i<=1;++i){
        float a=i*.83f;
        float facing=std::clamp(std::cos(a+h.yaw)*3.f,0.f,1.f);
        std::array<PointF,23> rib{};
        for(size_t j=0;j<rib.size();++j)
            rib[j]=dome(a,1.39f-1.58f*j/(rib.size()-1));
        Pen seam(rgb(0xC77B46,BYTE(255*facing)),2.6f);g.DrawLines(&seam,rib.data(),int(rib.size()));
    }
    g.Restore(clipped);
    Pen outline(rgb(furOutline),2.6f);outline.SetLineJoin(LineJoinRound);g.DrawPath(&outline,&cap);
    auto root=h.project(0,25,2),tip=h.project(7,13,-3);
    line(g,0x344E3D,6,root.X,root.Y,tip.X,tip.Y);
    line(g,0x759161,2,root.X-1,root.Y-1,tip.X-1,tip.Y);
    g.Restore(seated);
}

inline void fishBack(Graphics& g,const HeadSurface& h){
    auto p=[&](float x,float y,float z){return h.project(x,y,z);};
    float sway=std::clamp(-h.pose.yaw.velocity*2.4f+h.pose.pitch.velocity,-9.f,9.f);
    GraphicsPath tail;
    tail.AddBezier(p(72,59,-13),p(91,62,-15),p(104,48+sway,-20),p(115,45+sway,-22));
    tail.AddBezier(p(115,45+sway,-22),p(123,44+sway,-25),p(118,60+sway,-19),p(111,68+sway,-17));
    tail.AddBezier(p(111,68+sway,-17),p(125,83+sway,-15),p(122,96+sway,-19),p(113,92+sway,-19));
    tail.AddBezier(p(113,92+sway,-19),p(98,88+sway,-15),p(88,76,-10),p(73,77,-10));
    shape(g,tail,0xE7A844,furOutline,2.4f);
    curve(g,0xBF833F,1.8f,p(88,69,-9),p(99,67,-12),p(104,61+sway,-16),p(111,57+sway,-19));
    GraphicsPath body;
    body.AddBezier(p(-84,72,3),p(-89,48,6),p(-63,32,-5),p(-27,33,-7));
    body.AddBezier(p(-27,33,-7),p(12,29,-12),p(61,36,-12),p(83,57,-10));
    body.AddBezier(p(83,57,-10),p(94,66,-8),p(88,76,-5),p(76,81,-2));
    body.AddBezier(p(76,81,-2),p(23,87,22),p(-36,85,21),p(-71,94,13));
    body.AddBezier(p(-71,94,13),p(-81,94,14),p(-86,84,6),p(-84,72,3));
    shape(g,body,0xF2C959,furOutline,2.5f);
}

// Round stuffed snout. Its eye and gill sit on the curved surface, including
// when the head turns far enough for the cat's nearer ear to hide the snout.
inline void fishSnout(Graphics& g,const HeadSurface& h,bool front){
    constexpr float radius=24;
    auto center=h.project(-84,73,18);
    float depth=18*h.cy+84*h.sy;
    if(front && depth<=-radius)return;
    auto state=g.Save();
    if(front && depth<0){
        float visible=std::sqrt(std::max(0.f,1-depth*depth/(radius*radius)));
        GraphicsPath nearCap;nearCap.AddArc(center.X-radius*visible,center.Y-19*visible,
                                           2*radius*visible,38*visible,0,360);nearCap.CloseFigure();
        g.SetClip(&nearCap,CombineModeIntersect);
    }
    oval(g,0xF4CB60,center.X-radius,center.Y-19,2*radius,38);
    // Carry the outer ink around the nose only; the cheek flows into the hood.
    GraphicsPath nose;nose.AddArc(center.X-radius,center.Y-19,2*radius,38.f,83.f,192.f);
    Pen noseInk(rgb(furOutline),2.3f);g.DrawPath(&noseInk,&nose);
    auto patch=[&](float angle,float y,float offset){
        float r=std::sqrt(std::max(0.f,1-y*y/(19*19)))*(radius+offset);
        return h.project(-84+r*std::sin(angle),73+y,18+r*std::cos(angle));
    };
    // A painted disk foreshortens with its local surface normal.
    auto disk=[&](unsigned color,float arc,float ry,float inset){
        std::array<PointF,36> ring{};
        for(size_t i=0;i<ring.size();++i){
            float t=i*6.2831853f/ring.size();
            ring[i]=patch(-.53f+arc*std::cos(t),-2+ry*std::sin(t),inset);
        }
        SolidBrush fill(rgb(color));g.FillPolygon(&fill,ring.data(),int(ring.size()));
    };
    disk(0x805F36,.37f,8.4f,.3f);disk(0xFFF7D6,.32f,7.2f,.5f);disk(0x352B29,.13f,3.7f,.75f);
    curve(g,0xCC9640,1.6f,patch(.46f,-7,0),patch(.66f,-2,0),patch(.63f,6,0),patch(.40f,10,0));
    g.Restore(state);
}

inline void fishBand(Graphics& g,const HeadSurface& h,bool front){
    // Sweep the padded brow around an elliptical cross-section. The tangent
    // longitudes move as the skull turns; stitched scales stay on the fabric.
    auto fabric=[&](float a,float height,float padding){
        float c=std::cos(a);
        return h.project((85+padding)*std::sin(a),73-20*c+height,(64+padding)*c);
    };
    // On the far side, the ear covers the end of the band as it goes behind the skull.
    float tangent=std::atan2(85*h.cy,64*h.sy);
    float first=std::max(-1.93f,tangent-3.14159265f),last=std::min(1.86f,tangent);
    if(front){
        float phase=std::atan2(85*h.sy,64*h.cy);
        float limit=std::acos(12.f/std::hypot(85*h.sy,64*h.cy));
        first=std::max(first,-limit-phase);last=std::min(last,limit-phase);
    }
    constexpr int samples=47;
    std::array<PointF,2*samples> outline{};
    std::array<PointF,samples> hem{};
    for(int i=0;i<samples;++i){
        float a=first+(last-first)*i/(samples-1);
        float c=std::cos(a),taper=1-.56f*std::clamp((a-1.12f)/.66f,0.f,1.f);
        outline[i]=fabric(a,(-10-3*c)*taper,-4*taper);
        hem[i]=fabric(a,(9+3*c)*taper,5*taper);
        outline[2*samples-1-i]=hem[i];
    }
    GraphicsPath band;band.AddPolygon(outline.data(),int(outline.size()));
    shape(g,band,0xF4CB60,0x8F6C36,0);
    Pen piping(rgb(0xA88240),1.7f);g.DrawLines(&piping,outline.data(),samples);
    Pen hemThread(rgb(0xD4A343),2.4f);g.DrawLines(&hemThread,hem.data(),samples);
    auto state=g.Save();g.SetClip(&band,CombineModeIntersect);
    for(int i=-3;i<=3;++i){
        float a=i*.30f;
        if(a<first || a>last)continue;
        curve(g,0xD6A643,1.6f,fabric(a-.055f,-2,3),fabric(a-.045f,4,3),
              fabric(a+.045f,4,3),fabric(a+.055f,-2,3));
    }
    g.Restore(state);
}

struct ConeRings {
    static constexpr int count=64;
    std::array<PointF,count> lip{},neck{};
    explicit ConeRings(const HeadSurface& h){
        // Use the same cheek tangent, jaw extension, and head roll as the face.
        float width=std::hypot(h.cy,72.f/82.f*h.sy);
        float jaw=22.f*std::max(0.f,h.sp);
        for(int i=0;i<count;++i){
            float a=i*6.2831853f/count,c=std::cos(a),s=std::sin(a);
            lip[i]=h.place(114*width*c+5*h.sy,107-eyeY+67*s+jaw+4*h.sp*s-4*h.sy*c);
            neck[i]=h.place(64*width*c-4*h.sy,148-eyeY+41*s+jaw-2*h.sy*c);
        }
    }
};

inline void coneWall(Graphics& g,const ConeRings& rings,bool front){
    constexpr int count=ConeRings::count;
    const auto& lip=rings.lip;const auto& neck=rings.neck;
    std::array<bool,count> isFront{};
    for(int i=0;i<count;++i){
        isFront[i]=lip[(i+1)%count].X<lip[i].X;
    }
    // Fill a whole continuous arc in one pass so the translucent shell has no seams.
    for(int i=0;i<count;++i){
        bool nearArc=isFront[i];
        if(isFront[(i+count-1)%count]==nearArc || (front && !nearArc))continue;
        std::array<PointF,count+1> outer{},inner{};
        int n=0,j=i;
        do{
            outer[n]=lip[j];inner[n]=neck[j];++n;j=(j+1)%count;
        }while(j!=i && isFront[j]==nearArc);
        outer[n]=lip[j];inner[n]=neck[j];++n;
        GraphicsPath wall;wall.AddLines(outer.data(),n);
        std::reverse(inner.begin(),inner.begin()+n);wall.AddLines(inner.data(),n);wall.CloseFigure();
        GraphicsPath opening;opening.AddPolygon(lip.data(),count);
        auto shell=g.Save();
        if(front)g.SetClip(&opening,CombineModeExclude);
        SolidBrush plastic(rgb(front?0xEDE1C8:0xDBE2D6,front?186:153));
        if(!front && nearArc)g.SetClip(&opening,CombineModeIntersect);
        g.FillPath(&plastic,&wall);
        if(!front && nearArc){g.Restore(shell);continue;}
        Pen binding(rgb(0x82796A),1.4f);g.DrawLines(&binding,inner.data(),n);
        if(front){
            // Two pearl snaps on the overlapping strip of plastic.
            int k=n/3;
            auto a=outer[k],b=inner[n-1-k];
            for(float t:{.35f,.67f}){
                float x=a.X+(b.X-a.X)*t,y=a.Y+(b.Y-a.Y)*t;
                oval(g,0xAA9E88,x-1.8f,y-1.6f,3.6f,3.2f);
                oval(g,0xFFF8E8,x-1.2f,y-1.3f,2.4f,2.1f);
            }
        }
        g.Restore(shell);
        Pen trim(rgb(front?0x403B37:0x66635B),front?3.4f:2.7f);
        trim.SetStartCap(LineCapRound);trim.SetEndCap(LineCapRound);
        g.DrawLines(&trim,outer.data(),n);
    }
}


inline void regionalHood(Graphics& g,const HeadSurface& h,ItemMask item){
    // Every landmark uses the skull projection; ears remain outside this small central crown.
    auto p=[&](float x,float y,float depth=22.f){return h.project(x,y,depth);};
    auto edge=[&](unsigned color,float w,PointF a,PointF b){line(g,color,w,a.X,a.Y,b.X,b.Y);};
    if(item&scallionHood){
        const auto a=p(0,58),b=p(-9,30),c=p(17,24);
        edge(ink,10,a,b);edge(0xA7C86A,6,a,b);edge(ink,10,a,c);edge(0x88B65C,6,a,c);
        auto leaf=p(-15,31);edge(0xC5D987,3,leaf,b);
    }else if(item&chiliCrown){
        GraphicsPath pepper;pepper.AddBezier(p(-22,57),p(23,58),p(29,27),p(4,31));pepper.AddBezier(p(4,31),p(20,43),p(-16,39),p(-22,57));
        shape(g,pepper,0xD65340,ink,2.5f);edge(0xF5AC6C,2,p(-9,50,25),p(9,42,25));edge(ink,6,p(5,32),p(1,21));edge(0x69974E,3,p(5,32),p(1,21));
    }else if(item&crabCrown){
        GraphicsPath shell;shell.AddBezier(p(-27,61),p(-33,25),p(33,25),p(27,61));shell.CloseFigure();shape(g,shell,0xD88242,ink,2.7f);
        for(int side:{-1,1}){edge(ink,5,p(side*21,49),p(side*34,39));edge(0xE89C55,3,p(side*21,49),p(side*34,39));edge(ink,5,p(side*34,39),p(side*39,28));edge(ink,5,p(side*34,39),p(side*27,29));}
        edge(0xF5B66C,2,p(-15,44,27),p(11,40,27));
    }
}
inline void dressedCat(Graphics& g,bool orange,bool paused,const HeadSurface& h,GraphicsPath& face,ItemMask item){
    if(item&recoveryCone){
        const ConeRings rings(h);
        coneWall(g,rings,false);cat(g,orange,paused,h,face);coneWall(g,rings,true);
        return;
    }
    if(item&fishHood){fishBack(g,h);fishBand(g,h,false);fishSnout(g,h,false);}
    cat(g,orange,paused,h,face);
    if(item&fishHood){fishBand(g,h,true);fishSnout(g,h,true);}
    else if(item&pumpkinHat)pumpkin(g,h);
    regionalHood(g,h,item);
}

inline void paw(Graphics& g, PointF grip, PointF shoulder, int side, bool orange) {
    // A tucked elbow hangs below and outside the shoulder. As the grip moves
    // away, smoothly take up the slack while keeping the paw on its target.
    const float dx=grip.X-shoulder.X, dy=grip.Y-shoulder.Y;
    const float distance=std::hypot(dx,dy);
    float slack=std::clamp((82.f-distance)/50.f,0.f,1.f);
    slack=slack*slack*(3.f-2.f*slack);
    // The handle arm bows underneath its reach; the near-vertical spatula
    // arm folds out at the elbow. Limit curvature to keep the inner wrist smooth.
    const float bend=slack*std::min(24.f,distance*.42f)/std::max(1.f,distance);
    PointF elbow{shoulder.X+dx*.53f+dy*bend,
                 shoulder.Y+dy*.53f-dx*bend+3.f};
    constexpr int steps=20;
    std::array<PointF,steps+1> outer,inner;
    PointF tangent{},normal{},shoulderTangent{};
    for (int i=0;i<=steps;++i) {
        float t=float(i)/steps, u=1-t;
        PointF center{u*u*shoulder.X+2*u*t*elbow.X+t*t*grip.X,
                      u*u*shoulder.Y+2*u*t*elbow.Y+t*t*grip.Y};
        float tx=u*(elbow.X-shoulder.X)+t*(grip.X-elbow.X);
        float ty=u*(elbow.Y-shoulder.Y)+t*(grip.Y-elbow.Y);
        float length=std::max(.01f,std::hypot(tx,ty));
        tangent={tx/length,ty/length};
        if (i==0) shoulderTangent=tangent;
        normal={tangent.Y,-tangent.X};
        float half=11.5f+2.f*t-8.f*t*u;
        outer[i]={center.X+normal.X*half,center.Y+normal.Y*half};
        inner[steps-i]={center.X-normal.X*half,center.Y-normal.Y*half};
    }
    // Start the ink outside the buried shoulder cap.
    constexpr int inset=3;
    GraphicsPath exposed;
    exposed.AddLines(outer.data()+inset,steps+1-inset);
    exposed.AddBezier(outer.back(),outer.back()+PointF(tangent.X*15,tangent.Y*15),
                      inner.front()+PointF(tangent.X*15,tangent.Y*15),inner.front());
    exposed.AddLines(inner.data(),steps+1-inset);
    // Round the upper arm into the shoulder.
    PointF cap{shoulderTangent.X*9,shoulderTangent.Y*9};
    GraphicsPath filledArm;
    filledArm.AddLines(outer.data(),inset+1);
    filledArm.AddPath(&exposed,true);
    filledArm.AddLines(inner.data()+steps-inset,inset+1);
    filledArm.AddBezier(inner.back(),inner.back()-cap,outer.front()-cap,outer.front());
    // Fade the buried cap into the torso; only the visible foreleg
    // needs its solid coat colour, especially on the contrasting orange skin.
    const float invLength=1.f/std::max(1.f,distance);
    PointF padding{20.f*dx*invLength,20.f*dy*invLength};
    const unsigned color=orange ? 0xF3E7D6 : fur;
    LinearGradientBrush fill(shoulder-padding,grip+padding,rgb(color,0),rgb(color));
    Color colors[]={rgb(color,0),rgb(color,0),rgb(color),rgb(color)};
    const float span=distance+40.f;
    REAL stops[]={0,20.f/span,29.f/span,1};
    fill.SetInterpolationColors(colors,stops,4);
    g.FillPath(&fill,&filledArm);
    Pen pen(rgb(furOutline),2.1f);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    pen.SetLineJoin(LineJoinRound);
    g.DrawPath(&pen,&exposed);
    const auto& inside=side<0 ? outer : inner;
    Pen crease(rgb(orange ? 0xB7A392 : 0x605C5E),2.f);
    crease.SetStartCap(LineCapRound);
    crease.SetEndCap(LineCapRound);
    crease.SetLineJoin(LineJoinRound);
    g.DrawLines(&crease,inside.data()+(side<0 ? 4 : 1),steps-4);
}

inline void draw(Graphics& g, const Game& game, const Motion& m,NoodleVisuals* noodles=nullptr) {
    if(noodles && !game.paused)noodles->update(m,game.potStaples);
    const TrayLayout layout(game.equipped);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    using IdleAction=kitchen::CatPose::IdleAction;
    const auto idle=game.paused?IdleAction::none:m.cat.idleAction;
    const float idleWeight=game.paused?0:m.cat.idleWeight;
    int idleTray=-1;float nearest=10000;
    if(idle==IdleAction::pokeLeft || idle==IdleAction::pokeRight){
        const bool left=idle==IdleAction::pokeLeft;
        const kitchen::Vec root{left?134.f:246.f,186};
        for(int id=0;id<ingredientCount;++id)if(game.displayed(id) && isSeasoning(id)==left){
            const float distance=(layout.trays[id].center-root).length();
            if(distance<nearest){idleTray=id;nearest=distance;}
        }
    }
    const float spoonAge=float(m.now-m.scoopStart);
    const bool scooping=spoonAge>=0 && spoonAge<.30f;
    auto drawTrays=[&](bool behind){
        for(int id:layout.order)if(game.displayed(id) && (layout.trays[id].center.y<180)==behind)
            tray(g,layout.trays[id],id,game.biasedIngredient(id),!scooping || id!=m.scoopKind,id==idleTray?m.cat.idleTap:0,game.biasChance);
    };
    // Upper boxes sit behind the head and its accessories.
    const auto backTrays=g.Save();
    g.TranslateTransform(faceX,240);g.ScaleTransform(.92f,.92f);g.TranslateTransform(-faceX,-218);
    drawTrays(true);g.Restore(backTrays);
    const HeadSurface head(m);
    GraphicsPath face;
    head.outline(face);
    const auto bracing=g.Save();
    const float brace=m.bracePulse();
    Matrix bodyPose;
    bodyPose.Translate(faceX,282);
    bodyPose.Scale(1.f+.022f*brace,1.f-.033f*brace);
    bodyPose.Translate(-faceX,-282);
    g.MultiplyTransform(&bodyPose);
    dressedCat(g,game.equipped & orangeCat,game.paused,head,face,game.equipped);
    g.Restore(bracing);
    face.Transform(&bodyPose);
    const float sweatAge=float(m.now-m.lastEffort);
    if(sweatAge>=0 && sweatAge<.40f && !game.paused){
        for(int side:{-1,1})for(int n=0;n<2;++n){
            float t=(sweatAge-n*.065f)/.33f;
            if(t<0 || t>=1)continue;
            auto at=head.rim(faceX+side*76,82+n*13);
            float x=at.X+side*(8+25*t),y=at.Y-17*t+11*t*t;
            auto droplet=g.Save();g.TranslateTransform(x,y);g.RotateTransform(side*(55.f+n*14));
            g.ScaleTransform(1.f-.6f*t,1.f-.6f*t);
            GraphicsPath drop;
            drop.AddBezier(0.f,6.f,-2.f,2.f,-5.f,-3.f,-3.f,-6.f);
            drop.AddBezier(-3.f,-6.f,2.f,-11.f,7.f,-5.f,0.f,6.f);
            shape(g,drop,0xA8E4EC,0x517883,1.3f);
            g.Restore(droplet);
        }
    }

    // Set the kitchen in front of the seated kitten, leaving its shoulders and
    // curled tail visible above the rim at desktop scale.
    auto kitchenState=g.Save();
    Matrix kitchenToScene;
    kitchenToScene.Translate(faceX,240);
    kitchenToScene.Scale(.92f,.92f);
    kitchenToScene.Translate(-faceX,-218);
    g.MultiplyTransform(&kitchenToScene);
    kitchenToScene.Invert();
    face.Transform(&kitchenToScene);
    drawTrays(false);

    const Bowl bowl(m);
    PointF handle=bowl.handlePoint(1.45f);
    const auto pose=m.wokPose();
    Matrix panPose;
    panPose.Translate(pose.center.x,pose.center.y);
    panPose.Rotate(pose.angle*57.2957795f);
    panPose.Translate(-190,-218);
    panPose.TransformPoints(&handle,1);
    const auto pot=g.Save();
    g.MultiplyTransform(&panPose);
    wokInterior(g,bowl,game.equipped&agedWok?2:(game.equipped&creamWok?1:0));
    g.Restore(pot);
    rice(g,m,game,FoodLayer::inWok,noodles);
    const auto front=g.Save();
    g.MultiplyTransform(&panPose);
    wokFront(g,bowl,game.equipped&agedWok?2:(game.equipped&creamWok?1:0));
    g.Restore(front);
    const float x=pose.center.x;
    const float y=pose.center.y+28;

    const float shoulderShift=m.cat.lean.value*.25f;
    PointF leftRoot{152+shoulderShift,148}, rightRoot{230+shoulderShift,148};
    leftRoot.Y+=4.4f*brace;rightRoot.Y+=4.4f*brace;
    const float left=m.cat.leftReach.value, right=m.cat.rightReach.value;
    PointF rightGrip{246,182};
    panPose.TransformPoints(&rightGrip,1);
    float inspectTilt=0;
    if(idle==IdleAction::inspectSpatula){
        const float age=float(m.now-m.cat.idleStart);
        rightGrip.Y-=idleWeight*(15+2*std::sin(age*2.8f));
        inspectTilt=idleWeight*(-16+6*std::sin(age*2.3f));
    }
    auto utensil=g.Save();
    g.TranslateTransform(rightGrip.X,rightGrip.Y);
    g.RotateTransform(pose.angle*57.2957795f+inspectTilt);
    spatula(g,game.equipped&wideSpatula?2:(game.equipped&woodSpatula?1:0));
    g.Restore(utensil);
    auto leftTray=layout.trays[m.handTray[0]].center,rightTray=layout.trays[m.handTray[1]].center;
    if(scooping){
        leftTray=layout.trays[m.scoopKind].center;
        float t=std::clamp((spoonAge-.07f)/.18f,0.f,1.f);
        leftTray=leftTray+(kitchen::Vec{x-13,y-29}-leftTray)*t;
        leftTray.y-=14*std::sin(3.14159f*t);
        const float spoonScale=layout.trays[m.scoopKind].scale;
        spoon(g,leftTray.x,leftTray.y,24*t,t<.7f,spoonScale,ingredientColors[m.scoopKind]);
        leftTray.x+=9*spoonScale;leftTray.y-=12*spoonScale;
    }
    const float spoonReach=scooping?std::max(left,std::min(1.f,spoonAge/.045f)*std::clamp((.30f-spoonAge)/.05f,0.f,1.f)):left;
    handle.X+=(leftTray.x-handle.X)*spoonReach;handle.Y+=(leftTray.y-handle.Y)*spoonReach;
    rightGrip.X+=(rightTray.x-rightGrip.X)*right;rightGrip.Y+=(rightTray.y-rightGrip.Y)*right;
    if(idleTray>=0){
        const auto& box=layout.trays[idleTray];
        PointF touch{box.center.x+(box.mirrored?-4.f:4.f)*box.scale,box.center.y-3+m.cat.idleTap*2};
        auto& grip=idle==IdleAction::pokeLeft?handle:rightGrip;
        grip.X+=(touch.X-grip.X)*idleWeight;grip.Y+=(touch.Y-grip.Y)*idleWeight;
    }
    auto arms=g.Save();
    g.SetClip(&face,CombineModeExclude);
    paw(g,handle,leftRoot,-1,game.equipped & 8);
    paw(g,rightGrip,rightRoot,1,game.equipped & 8);
    g.Restore(arms);

    rice(g,m,game,FoodLayer::exposed,noodles);
    // Short individual bursts overlap, so a fast typist gets a continuous rain.
    constexpr kitchen::Vec servingSpot=kitchen::servingCenter;
    for (const auto& burst : m.rain) {
        float age=float(m.now-burst.start);
        if(age<0 || age>.30f || (burst.landed && !burst.forBox))continue;
        int id=burst.variety;
        auto origin=layout.trays[id].center;
        if(needsSpoon(id))origin={x-20,y-34};
        int count=sprinklePieces(id);
        for(int i=0;i<count;++i){
            auto piece=burst.firstPiece+i;
            auto dest=wokToppingPoint(m,piece,bottomRow(std::max(m.landedPieces,piece+1),36));
            if(needsSpoon(id))dest=grainPoint(m,m.grains[5+i*3]);
            if(burst.forBox)dest={servingSpot.x,servingSpot.y};
            float delay=(needsSpoon(id)?.18f:0.f)+i*.013f;
            float t=(age-delay)/(.30f-delay);
            if(t<0 || t>1)continue;
            float u=1-t;
            morsel(g,id,u*origin.x+t*dest.X,u*origin.y+t*dest.Y-4*t*u*(needsSpoon(id)?5:30),
                   kitchenPieceScale(id),(needsSpoon(id)?0.f:t*100+i*40));
        }
    }
    rice(g,m,game,FoodLayer::inAir,noodles);
    const float aromaAge=float(m.now-m.lastAroma);
    if(aromaAge>=0 && aromaAge<.75f){
        for(int n=0;n<5;++n){float t=aromaAge/.75f;float xx=x-30+n*15,yy=y-50-24*t-4*std::sin(n*2.f);line(g,0xF2B65D,3*(1-t),xx,yy+5,xx+2,yy-4,BYTE(255*(1-t)));}
        const auto aroma=msg::aromaFlash.format(m.aromaFlash);
        ui_font::TextFont font(aroma,15,true);SolidBrush gold(rgb(0xD8943E,BYTE(255*(1-aromaAge/.75f))));
        g.DrawString(aroma.c_str(),-1,&font.font,PointF(x-25,y-70-aromaAge*22),&gold);
    }
    const float fullAge=float(m.now-m.lastFull);
    if(fullAge>=0 && fullAge<.65f){
        const auto cue=g.Save();g.MultiplyTransform(&panPose);g.TranslateTransform(std::sin(fullAge*55)*1.2f,0);GraphicsPath rim;bowl.rim(rim);Pen flash(rgb(0xE5BD67,BYTE(200*(1-fullAge/.65f))),2);g.DrawPath(&flash,&rim);g.Restore(cue);
        ui_font::TextFont font(msg::wokFullHint.wide(),12,true);SolidBrush inkBrush(rgb(0x715B39));
        g.DrawString(msg::wokFullHint.wide(),-1,&font.font,PointF(x-64,y+48),&inkBrush);
    }
    float boxing=float(m.now-m.lastBox);
    if(boxing>=0 && boxing<receiptDuration && game.lastDish>=0 && !(m.isHeavy() && m.heavyWorked>0)){
        auto receipt=g.Save();
        g.TranslateTransform(servingSpot.x,servingSpot.y);
        auto dish=g.Save();
        const auto pop=servingPop(boxing);
        g.TranslateTransform(0,33);g.ScaleTransform(pop.x,pop.y);g.TranslateTransform(0,-33);
        servedDish(g,&game.lastPortions,&m.boxedToppings,game.lastStaples);
        g.Restore(dish);
        servingCounts(g,game.lastPortions);
        const auto& paid=game.lastReward;
        const std::wstring name=msg::dishPayout.format(game.lastSlot>=0?std::wstring(taste::dishes[game.lastSlot]):dishTitle(game.lastDish,game.lastStaples),paid.total());
        std::vector<std::wstring> lines{msg::dishBasePrice.format(paid.base)};
        if(paid.extras)lines.push_back(msg::bonusAmount.format(addOnNames[paid.amountTier], paid.extras));
        if(paid.heavy)lines.push_back(msg::bonusAmount.format(heavyRewardNames[paid.tier], paid.heavy));
        if(paid.aroma)lines.push_back(msg::aromaBonus.format(paid.aroma));
        if(paid.bonus)lines.push_back(msg::discoveryBonus.format(paid.bonus));
        if(paid.completedRegions)lines.push_back(msg::regionGiftReady.wide());
        ui_font::TextFont title(name,13,true);
        RectF titleBounds,detailBounds;
        g.MeasureString(name.c_str(),-1,&title.font,PointF(0,0),&titleBounds);
        float longest=titleBounds.Width;
        for(const auto& row:lines){
            ui_font::TextFont detail(row,10.5f,true);
            g.MeasureString(row.c_str(),-1,&detail.font,PointF(0,0),&detailBounds);
            longest=std::max(longest,detailBounds.Width);
        }
        const float width=std::clamp(longest+16,164.f,352.f);
        roundBox(g,0x504238,-width/2,35,width,27+17.f*lines.size(),8);
        StringFormat format;format.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush label(rgb(0xFFF9EB)),gold(rgb(0xFFDA8A));
        g.DrawString(name.c_str(),-1,&title.font,RectF(-width/2+6,36,width-12,21),&format,&label);
        for(size_t n=0;n<lines.size();++n){
            ui_font::TextFont detail(lines[n],10.5f,true);
            g.DrawString(lines[n].c_str(),-1,&detail.font,RectF(-width/2+8,59+17.f*n,width-16,18),&format,&gold);
        }
        const float life=paid.tier==1?.9f:(paid.tier==2?1.1f:1.4f);
        if(paid.tier>0 && boxing<life){
            const int count=paid.tier==1?8:(paid.tier==2?14:22);const float t=boxing/life;
            for(int n=0;n<count;++n){float a=n*2.39996f,xx=std::cos(a)*(62+35*t),yy=-8-std::abs(std::sin(a))*27-36*t+14*t*t;float radius=(n%3+2.f)*(1-t*.7f);auto sparkle=g.Save();g.TranslateTransform(xx,yy);if(paid.tier==3)g.RotateTransform(t*140+n*17.f);
                PointF points[]={{0,-radius},{radius*.27f,-radius*.27f},{radius,0},{radius*.27f,radius*.27f},{0,radius},{-radius*.27f,radius*.27f},{-radius,0},{-radius*.27f,-radius*.27f}};SolidBrush star(rgb(n%2?0xFFF3CB:0xEFC56B,BYTE(255*(1-t))));g.FillPolygon(&star,points,8);g.Restore(sparkle);
            }
        }
        g.Restore(receipt);
    }else if(m.isHeavy()){
        const bool keyMode=game.controls.usesKeyboard(),both=game.controls.toss==TossControl::both;
        const float w=both?320.f:(keyMode?260.f:174.f);
        const float duration=m.heavyTarget>0?m.heavyTarget:m.heavySeconds();
        const float fraction=std::clamp(m.heavyWorked/duration,0.f,1.f);
        roundBox(g,0x504238,servingSpot.x-w/2,servingSpot.y-10,w,51,8);
        SolidBrush label(rgb(0xFFF2CA));
        std::wstring title=m.awaitingHeavyToss()?msg::heavyWokTossAgain.wide():
                           m.finishingHeavyToss()?msg::heavyWokTossing.wide():msg::heavyWokShakeFast.wide();
        if(keyMode && !m.finishingHeavyToss())title=m.awaitingHeavyToss()?msg::releaseAndTapToToss.wide():msg::holdTossKeyToCharge.format(keycode::label(game.controls.key));
        if(both && !m.finishingHeavyToss())title=m.awaitingHeavyToss()?msg::heavyWokTossAgain.wide():msg::shakeOrHoldTossKey.format(keycode::label(game.controls.key));
        ui_font::TextFont font(title,13,true);
        g.DrawString(title.c_str(),-1,&font.font,PointF(servingSpot.x-w/2+7,servingSpot.y-8),&label);
        roundBox(g,0x756458,servingSpot.x-w/2+8,servingSpot.y+15,w-16,8,4);
        if(fraction>0)roundBox(g,0xFFCF71,servingSpot.x-w/2+8,servingSpot.y+15,std::max(4.f,(w-16)*fraction),8,4);
        int tenths=int(std::ceil(std::max(0.f,duration-m.heavyWorked)*10));
        std::wstring status=m.awaitingHeavyToss()?msg::pushOutThenSnapBack.wide():
                            m.finishingHeavyToss()?msg::servingOnTheCatch.wide():
                            msg::shakeSecondsRemaining.format(tenths/10, tenths%10);
        if(keyMode && !m.finishingHeavyToss())status=m.awaitingHeavyToss()?msg::pressKeyToServe.format(keycode::label(game.controls.key)):msg::holdSecondsRemaining.format(tenths/10, tenths%10);
        if(both && !m.finishingHeavyToss())status=m.awaitingHeavyToss()?msg::flickOrPressKeyToServe.format(keycode::label(game.controls.key)):msg::shakeOrHoldSecondsRemaining.format(tenths/10, tenths%10);
        ui_font::TextFont detail(status,11,true);
        g.DrawString(status.c_str(),-1,&detail.font,PointF(servingSpot.x-w/2+7,servingSpot.y+25),&label);
    }else if(game.progress || m.landedPieces || game.controls.usesKeyboard()){
        const int needed=game.requiredTosses();
        std::wstring hint;
        if(game.progress==Game::batchSize)
            hint=msg::tossesUntilServing.format(std::max(1,needed-game.tosses));
        else hint=msg::tossAndCookingProgress.format(std::min(needed,game.tosses), needed, game.progress);
        if(game.controls.usesKeyboard())hint=(game.controls.toss==TossControl::both?msg::mouseAndKeyTossHint.format(keycode::label(game.controls.key),hint):msg::keyTossHint.format(keycode::label(game.controls.key),hint));
        ui_font::TextFont font(hint,13,true);
        float w=16.f+std::accumulate(hint.begin(),hint.end(),0.f,[](float sum,wchar_t c){
            return sum+(c>=0x3000?13.f:7.8f);
        });
        roundBox(g,0x504238,servingSpot.x-w/2,servingSpot.y-10,w,23,8);
        SolidBrush label(rgb(0xFFF2CA));
        g.DrawString(hint.c_str(),-1,&font.font,PointF(servingSpot.x-w/2+6,servingSpot.y-9),&label);
    }
    g.Restore(kitchenState);
}
}
