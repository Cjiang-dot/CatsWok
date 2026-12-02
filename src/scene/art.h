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
    static constexpr const svg_asset::Asset* pieces[]={
        svg_asset::compiled::find("ingredients/scallion"),
        svg_asset::compiled::find("ingredients/egg"),
        svg_asset::compiled::find("ingredients/salt"),
        svg_asset::compiled::find("ingredients/chilli"),
        svg_asset::compiled::find("ingredients/soy"),
        svg_asset::compiled::find("ingredients/cilantro"),
        svg_asset::compiled::find("ingredients/sprouts"),
        svg_asset::compiled::find("ingredients/sausage"),
        svg_asset::compiled::find("ingredients/soybean-paste"),
        svg_asset::compiled::find("ingredients/spice13"),
        svg_asset::compiled::find("ingredients/vinegar"),
        svg_asset::compiled::find("ingredients/dark-soy"),
        svg_asset::compiled::find("ingredients/garlic"),
        svg_asset::compiled::find("ingredients/chili-oil"),
        svg_asset::compiled::find("ingredients/pickled-pepper"),
        svg_asset::compiled::find("ingredients/pepper-powder"),
        svg_asset::compiled::find("ingredients/oyster"),
        svg_asset::compiled::find("ingredients/lard"),
        svg_asset::compiled::find("ingredients/chinese-chive"),
        svg_asset::compiled::find("ingredients/cabbage"),
        svg_asset::compiled::find("ingredients/greens"),
        svg_asset::compiled::find("ingredients/beef"),
        svg_asset::compiled::find("ingredients/pork"),
        svg_asset::compiled::find("ingredients/belly"),
        svg_asset::compiled::find("ingredients/sausage-dice"),
        svg_asset::compiled::find("ingredients/ham"),
        svg_asset::compiled::find("ingredients/shrimp"),
        svg_asset::compiled::find("ingredients/hairy-crab"),
        svg_asset::compiled::find("ingredients/swimming-crab"),
        svg_asset::compiled::find("ingredients/pickled-beans"),
        svg_asset::compiled::find("ingredients/preserved-mustard"),
        svg_asset::compiled::find("ingredients/intestine"),
        svg_asset::compiled::find("ingredients/offal"),
    };
    static_assert(std::size(pieces)==ingredientCount);
    static_assert([]{for(auto* p:pieces)if(!p)return false;return true;}(),"ingredient SVG missing");
    if(kind>=0 && kind<ingredientCount)svg_asset::render(g,*pieces[kind],alpha);
    g.Restore(state);
}

inline void spoon(Graphics& g,float x,float y,float tilt,bool full,float scale=1.f,unsigned filling=0x69402A,int kind=-1){
    auto state=g.Save();g.TranslateTransform(x,y);g.RotateTransform(tilt);
    g.ScaleTransform(scale,scale);
    using svg_asset::compiled::find;
    static constexpr auto* plain=find("utensils/spoon-plain");
    static constexpr auto* regular=find("utensils/spoon-soy");
    static constexpr auto* dark=find("utensils/spoon-dark-soy");
    static constexpr auto* thick=find("utensils/spoon-oyster");
    static constexpr auto* ceramic=find("utensils/spoon-vinegar");
    static constexpr auto* paste=find("utensils/spoon-soybean-paste");
    static_assert(plain && regular && dark && thick && ceramic && paste,"spoon SVG missing");
    const auto* asset=kind==soy?regular:kind==darkSoy?dark:kind==oyster?thick:kind==vinegar?ceramic:kind==soybeanPaste?paste:plain;
    svg_asset::renderPaint(g,*asset,255,[&](std::size_t i,unsigned color){return i==3 && full?filling:color;});
    g.Restore(state);
}

inline void tray(Graphics& g,const TrayPlacement& placement,int id,bool selected,bool spoonInside=true,float nudge=0,int chance=80){
    auto state=g.Save();g.TranslateTransform(placement.center.x,placement.center.y);
    g.ScaleTransform(placement.mirrored?-placement.scale:placement.scale,placement.scale);
    // Long and short edges lie on opposite 30-degree axes.
    PointF hull[std::size(trayHull)];
    for(size_t i=0;i<std::size(trayHull);++i)hull[i]={trayHull[i].x,trayHull[i].y};
    const auto* layers=trayAsset->layers;
    const auto& vertex=layers[1].commands[3].p;
    const PointF corner{vertex[0],vertex[1]};
    auto paint=[&](int i){svg_asset::render(g,{trayAsset->name,layers+i,1});};
    auto recolor=[&](int i,unsigned c){svg_asset::renderPaint(g,{trayAsset->name,layers+i,1},255,
        [=](std::size_t,unsigned){return c;});};
    paint(1);
    if(catalog[id].price>=95)paint(2);
    GraphicsPath edges;
    edges.AddPolygon(hull,int(std::size(hull)));
    auto contents=g.Save();
    g.SetClip(&edges,CombineModeIntersect);
    if(nudge)g.TranslateTransform(nudge*.7f,-nudge*.8f);
    if(isWet(id)){
        recolor(3,ingredientColors[id]);paint(10);
        if(id==soybeanPaste || id==chiliOil || id==lard)
            for(int n=0;n<4;++n)morsel(g,id,-12.f+n*7,1.f+n*2,1.05f,n*31.f);
    } else {
        // Contents remain visible below the lip through the front plastic wall.
        recolor(4,ingredientColors[id]);recolor(5,ingredientColors[id]);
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
    paint(6);paint(7);paint(8);paint(9);
    PointF frontRim[]={hull[0],corner,hull[2]};
    edges.StartFigure();edges.AddLines(frontRim,3);
    edges.StartFigure();edges.AddLine(corner.X,corner.Y,hull[4].X,hull[4].Y);
    Pen outline(rgb(layers[0].stroke,BYTE(255*layers[0].strokeOpacity)),layers[0].width);
    outline.SetLineJoin(LineJoinRound);
    g.DrawPath(&outline,&edges);
    if(needsSpoon(id) && spoonInside)spoon(g,3,3,-10,true,1,ingredientColors[id],id);
    if(id==soy || id==darkSoy || id==vinegar || id==oyster || id==soybeanPaste || id==chiliOil){
        const unsigned mark=id==soy?0x995740:(id==darkSoy?0x85712F:(id==vinegar?0x81516B:(id==oyster?0xAB7C45:(id==soybeanPaste?0xB4A15A:0xDB713D))));
        recolor(11,mark);
    }
    if(catalog[id].price>=95){paint(12);paint(13);}
    if(selected){
        paint(14);recolor(15,biasColor(chance));
    }
    g.Restore(state);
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
    static constexpr auto* box=svg_asset::compiled::find("serving/foam-box");
    static_assert(box && box->count==7,"serving box SVG layer mismatch");
    const auto* layers=box->layers;
    GraphicsPath body,side,lip;
    auto append=[](GraphicsPath& path,const svg_asset::Layer& layer){
        svg_asset::appendPath(path,layer,[](float x,float y){return PointF(x,y);});
    };
    append(body,layers[0]);append(side,layers[1]);append(lip,layers[2]);
    auto wall=[&]{
        svg_asset::fillPath(g,body,layers[0]);
        auto clip=g.Save();g.SetClip(&body,CombineModeIntersect);
        svg_asset::fillPath(g,side,layers[1]);g.Restore(clip);
        Pen silhouette(rgb(layers[0].stroke),layers[0].width);
        g.DrawPath(&silhouette,&body);
    };
    wall();
    svg_asset::render(g,{box->name,layers+2,5});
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
    wall();
    svg_asset::fillPath(g,lip,layers[2]);
    Pen rim(rgb(layers[2].stroke),layers[2].width);g.DrawPath(&rim,&lip);
    svg_asset::render(g,{box->name,layers+5,1});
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

inline const svg_asset::Asset& wokStyle(int appearance){
    static constexpr auto* iron=svg_asset::compiled::find("woks/iron");
    static constexpr auto* cream=svg_asset::compiled::find("woks/cream");
    static constexpr auto* aged=svg_asset::compiled::find("woks/aged");
    static_assert(iron && cream && aged && iron->count==5 && cream->count==5 && aged->count==7,"wok SVG layer mismatch");
    return *(appearance==1?cream:(appearance==2?aged:iron));
}
struct Bowl {
    float rimHeight,bottomX,bottomY;
    const svg_asset::Asset& skin;
    explicit Bowl(const Motion& m,int appearance=0):rimHeight(m.rimHeight()),
        bottomX(190.f),bottomY(256.f),skin(wokStyle(appearance)) {}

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

    void rimSegment(GraphicsPath& path,int section) const {
        // SVG is authored at rim height 32, with the same flat baseline.
        svg_asset::appendPath(path,skin.layers[section],[this](float x,float y){
            return PointF(x,218.f+rimHeight*((y-218.f)/32.f));
        });
    }
    void rim(GraphicsPath& path) const { rimSegment(path,0); }
    void front(GraphicsPath& path) const { rimSegment(path,4); }

};

inline void projectWokPath(GraphicsPath& path,const Bowl& bowl,const svg_asset::Layer& layer,bool fixedLower=false){
    svg_asset::appendPath(path,layer,[&](float x,float y,std::size_t command,std::size_t){
        return PointF(x,fixedLower && command>2?y:218.f+bowl.rimHeight*((y-218.f)/32.f));
    });
}

inline void wokInterior(Graphics& g,const Bowl& bowl,int appearance) {
    const bool cream=appearance==1,aged=appearance==2;
    const auto& skin=wokStyle(appearance);
    static constexpr auto* handle=svg_asset::compiled::find("woks/handle");
    static_assert(handle && handle->count==7,"wok handle SVG needs the grip, collar, and rivet");
    // The drawing's origin sits on the rim. Its longitudinal units are
    // hundredths of the bowl radius, so the grip follows the same pitch as the paw.
    auto drawHandle=[&](std::size_t first,std::size_t count){
        svg_asset::render(g,{handle->name,handle->layers+first,count},255,[&](float x,float y){
            auto point=bowl.handlePoint((100.f-x)/100.f);
            point.Y+=y;
            return point;
        },cream);
    };
    drawHandle(0,4);
    GraphicsPath rim;projectWokPath(rim,bowl,skin.layers[0]);
    const float back=218-bowl.rimHeight;
    svg_asset::fillPath(g,rim,skin.layers[0]);
    for(int i:{1,2}){
        GraphicsPath wash;
        projectWokPath(wash,bowl,skin.layers[i]);
        svg_asset::fillPath(g,wash,skin.layers[i]);
    }
    curve(g,cream?0xE7CCAB:0xB2C0BF,2.3f,{131,back+18},{141,back+10},{154,back+8},{164,back+7});
    curve(g,cream?0xAD9379:0x61757C,2.f,{bowl.bottomX-47,bowl.bottomY-14},
          {bowl.bottomX-42,bowl.bottomY-21},{bowl.bottomX-30,bowl.bottomY-24},{bowl.bottomX-20,bowl.bottomY-25});

    Pen border(rgb(ink),4);g.DrawPath(&border,&rim);
    // Lap the metal fitting over the rim so the joint remains visible at every pitch.
    drawHandle(4,3);
    if(aged)svg_asset::render(g,{skin.name,skin.layers+5,2});
}

inline void wokFront(Graphics& g,const Bowl& bowl,int appearance) {
    const bool cream=appearance==1;
    const auto& skin=wokStyle(appearance);
    GraphicsPath shell;projectWokPath(shell,bowl,skin.layers[3],true);
    svg_asset::fillPath(g,shell,skin.layers[3]);svg_asset::strokePath(g,shell,skin.layers[3]);
    GraphicsPath lip;projectWokPath(lip,bowl,skin.layers[4]);
    Pen rolled(rgb(skin.layers[4].stroke),skin.layers[4].width);
    g.DrawPath(&rolled,&lip);
    const float keel=bowl.bottomY+29;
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
        static constexpr auto* sprite=svg_asset::compiled::find("staples/wok-rice");
        static_assert(sprite && sprite->count==2,"wok rice SVG needs shadow and grain");
        const float dx=std::cos(grain.angle)*(1.7f+grain.variation),dy=std::sin(grain.angle)*1.65f;
        const float stain=m.visible[soy]?std::max(blend*.88f,(1-blend)*std::max(0.f,1-(grain.home-kitchen::Vec{5,0}).length()/18.f)):0;
        svg_asset::renderPaint(g,*sprite,BYTE(255*opacity),[&](std::size_t layer,unsigned color){
            if(layer==0)return color;
            return foodTint(riceTint(color,i%3?0xD7AB78:0xEDD0A1,stain),m.visible,game.blend);
        },[&](float x,float y){return PointF(p.X+x*.5f*dx,p.Y+x*.5f*dy+y);},i%3==0);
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
    static constexpr auto* steel=svg_asset::compiled::find("utensils/steel-spatula");
    static constexpr auto* wood=svg_asset::compiled::find("utensils/wood-spatula");
    static constexpr auto* wide=svg_asset::compiled::find("utensils/wide-spatula");
    static_assert(steel && wood && wide,"spatula SVG missing");
    const auto state=g.Save();
    if(appearance==2)g.ScaleTransform(1.18f,1.f);
    svg_asset::render(g,*(appearance==1?wood:(appearance==2?wide:steel)));
    g.Restore(state);
}

// Per-character artwork is imported in scene coordinates. Accessories use the original
// normalized head frame, and gameplay keeps its own eye line in core/head_projection.h.
struct HeadSurface : kitchen::HeadProjection<PointF> {
    using Projection=kitchen::HeadProjection<PointF>;
    const character::Skin& skin;
    float sx,syScale;
    explicit HeadSurface(const Motion& m,const character::Skin& s=character::active())
        :Projection(m),skin(s),sx(s.faceRadius.x/82.f),syScale(s.faceRadius.y/62.f){}
    PointF fit(PointF p)const{
        const auto o=skin.points[character::face];
        return {p.X+(o.x-faceX)+(p.X-faceX)*(sx-1),p.Y+(o.y-eyeY)+(p.Y-eyeY)*(syScale-1)};
    }
    float restY(float y)const{
        const float o=skin.points[character::face].y;
        return y+(eyeY-o)+(y-o)*(1.f/syScale-1);
    }
    PointF place(float x,float y)const{return fit(Projection::place(x,y));}
    PointF project(float x,float y,float z)const{return fit(Projection::project(x,y,z));}
    PointF surface(float x,float y)const{return fit(Projection::surface(x,y));}
    PointF artSurface(float x,float y)const{return surface((x-skin.points[character::face].x)/sx,restY(y));}
    PointF earRim(float x,float y,bool left)const{
        const float center=skin.points[character::face].x;
        const auto root=skin.points[left?character::earBaseL:character::earBaseR];
        const auto end=skin.points[left?character::earTipL:character::earTipR];
        const float base=restY(root.y),tip=restY(end.y);
        const float span=61.f*std::max(.15f,(base-tip)/(75.f-18.8f));
        // Measure sideways ear tilt in the local rest frame. The face roundness
        // stays independent of where an artist places either ear.
        const float sideways=(end.x-root.x)/sx-(left?132.f-145.f:250.2f-237.f);
        const float fromRoot=x-(faceX+(root.x-center)/sx);
        const float axis=sideways*fromRoot/std::max(16.f,std::abs(base-tip));
        return fit(Projection::rim(x,y,std::clamp((base+25.f-y+axis)/span,0.f,1.f)));
    }
    PointF rim(float x,float y)const{
        const float center=skin.points[character::face].x;
        const float divider=.5f*(skin.points[character::earBaseL].x+skin.points[character::earBaseR].x);
        return earRim(x,y,x<faceX+(divider-center)/sx);
    }
    float restX(float x)const{
        const float o=skin.points[character::face].x;
        return x+(faceX-o)+(x-o)*(1.f/sx-1);
    }
    PointF artRim(float x,float y)const{
        return rim(restX(x),restY(y));
    }
    void outline(GraphicsPath& path) const {
        svg_asset::appendPath(path,skin.paints[character::head]->layers[0],[this](float x,float y){return artRim(x,y);});
    }
};
template<class Map>
inline void skinPaint(Graphics& g,const svg_asset::Asset* art,Map map,bool alternate=false,float opacity=1){
    if(!art)return;
    for(std::size_t i=0;i<art->count;++i){
        auto layer=art->layers[i];layer.fill=layer.fillFor(alternate);layer.stroke=layer.strokeFor(alternate);
        layer.fillOpacity*=opacity;layer.strokeOpacity*=opacity;
        if(layer.ellipse[2]>0){
            const auto& e=layer.ellipse;std::array<PointF,64> pts{};
            for(std::size_t j=0;j<pts.size();++j){float a=float(j)*6.2831853f/pts.size();pts[j]=map(e[0]+e[2]*std::cos(a),e[1]+e[3]*std::sin(a));}
            GraphicsPath path;path.AddPolygon(pts.data(),int(pts.size()));svg_asset::fillPath(g,path,layer);svg_asset::strokePath(g,path,layer);
        }else{
            GraphicsPath path;svg_asset::appendPath(path,layer,map);svg_asset::fillPath(g,path,layer);svg_asset::strokePath(g,path,layer);
        }
    }
}
inline void eye(Graphics& g,const HeadSurface& head,int side,bool paused){
    using namespace character;
    const auto& skin=head.skin;const auto& p=head.pose;const bool left=side<0;
    const auto center=skin.points[left?eyeL:eyeR];const auto at=[&](float x,float y){return head.artSurface(x,y);};
    const float lid=paused?1.f:p.closure,hunt=std::clamp(p.hunt.value,0.f,1.f);
    if(head.straining && !paused){skinPaint(g,skin.paints[left?effortL:effortR],at);return;}
    if(lid>.94f){skinPaint(g,skin.paints[left?closedL:closedR],at);return;}
    static const auto circle=[]{
        std::array<PointF,64> result{};
        for(std::size_t i=0;i<result.size();++i){const float a=float(i)*6.2831853f/result.size();result[i]={std::cos(a),std::sin(a)};}
        return result;
    }();
    const float localX=(center.x-skin.points[face].x)/head.sx,localY=head.restY(center.y);
    for(Part slot:{left?rimL:rimR,left?irisL:irisR,left?pupilL:pupilR}){
        const auto& l=skin.paints[slot]->layers[0];const auto& e=l.ellipse;
        const bool pupil=slot==pupilL||slot==pupilR;
        float px=(e[0]-center.x)/head.sx,py=(e[1]-center.y)/head.syScale;
        float rx=e[2]/head.sx,ry=e[3]/head.syScale;
        if(pupil){px+=p.eyesX.value*(3.4f-hunt);py+=p.eyesY.value*(2.6f-hunt);rx+=hunt*1.7f;ry+=hunt*1.7f;}
        std::array<PointF,64> points;
        for(std::size_t i=0;i<points.size();++i)points[i]=head.surface(localX+px+rx*circle[i].X,localY+(py+ry*circle[i].Y)*(1.f-lid*.94f));
        if(l.fill!=svg_asset::none){
            SolidBrush brush(rgb(l.fill,BYTE(255*l.fillOpacity)));g.FillPolygon(&brush,points.data(),int(points.size()));
        }
        if(l.stroke!=svg_asset::none){
            GraphicsPath outline;outline.AddPolygon(points.data(),int(points.size()));svg_asset::strokePath(g,outline,l);
        }
    }
}
inline PointF tailPoint(const character::Skin& skin,const kitchen::CatPose& p,float x,float y,bool all){
    const auto w=character::tailWeight(skin,{x,y},all);
    return {x+w.x*(std::sin(p.tailPhase)*(7.f+p.hunt.value*3.f)),y+w.y*(std::sin(p.tailPhase*1.3f)*(4.f+p.hunt.value*2.f))};
}
inline void seatedBody(GraphicsPath& path,const kitchen::CatPose& p,const character::Skin& skin=character::active()){
    svg_asset::appendPath(path,skin.paints[character::body]->layers[0],[&](float x,float y){return tailPoint(skin,p,x,y,false);});
}
inline void cat(Graphics& g,bool orange,bool paused,const HeadSurface& head,GraphicsPath& facePath){
    const auto& skin=head.skin;const auto& bodyLayer=skin.paints[character::body]->layers[0];
    const auto& headLayer=skin.paints[character::head]->layers[0];
    GraphicsPath bodyPath;seatedBody(bodyPath,head.pose,skin);
    auto coat=[&](GraphicsPath& path,const svg_asset::Layer& l){auto p=l;p.fill=l.fillFor(orange);svg_asset::fillPath(g,path,p);};
    coat(bodyPath,bodyLayer);svg_asset::strokePath(g,bodyPath,bodyLayer,orange);
    skinPaint(g,skin.paints[character::tailDetail],[&](float x,float y){return tailPoint(skin,head.pose,x,y,true);},orange);
    skinPaint(g,skin.paints[character::bodyDetail],svg_asset::LocalPoint{},orange);
    if(orange)skinPaint(g,skin.paints[character::bib],svg_asset::LocalPoint{},true);
    coat(facePath,headLayer);
    const auto silhouette=g.Save();g.SetClip(&bodyPath,CombineModeExclude);
    svg_asset::strokePath(g,facePath,headLayer,orange);g.Restore(silhouette);
    const auto features=g.Save();g.SetClip(&facePath,CombineModeIntersect);
    const auto rim=[&](float x,float y){return head.artRim(x,y);};
    skinPaint(g,skin.paints[character::headDetail],rim,orange);
    const bool leftEar=head.sy>0;
    const auto attachment=skin.earHighlights[leftEar?0:1].position(head.pose.yaw.value);
    skinPaint(g,skin.paints[leftEar?character::foldL:character::foldR],[&](float x,float y){
        return head.earRim(head.restX(attachment.x+x),head.restY(attachment.y+y),leftEar);
    },orange,(145.f/255)*std::abs(head.sy));
    for(int side:{-1,1}){
        eye(g,head,side,paused);
        skinPaint(g,skin.paints[side<0?character::whiskersL:character::whiskersR],[&](float x,float y){return head.artSurface(x,y);},orange);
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
    static constexpr auto* asset=svg_asset::compiled::find("accessories/pumpkin-cap");
    static_assert(asset && asset->count==3 && asset->layers[0].count==6,"pumpkin SVG rig mismatch");
    constexpr float depth[][3]={{0,0,0},{3,0,0},{1,1,0},{0,2,0},{45,45,0}};
    GraphicsPath cap;
    svg_asset::appendPath(cap,asset->layers[0],[&](float x,float y,std::size_t c,std::size_t v){
        const float z=depth[c][v];
        return h.project(x*h.cy-z*h.sy,y,x*h.sy+z*h.cy);
    });
    svg_asset::fillPath(g,cap,asset->layers[0]);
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
    svg_asset::strokePath(g,cap,asset->layers[0]);
    for(std::size_t i=1;i<asset->count;++i){
        GraphicsPath stem;
        svg_asset::appendPath(stem,asset->layers[i],[&](float x,float y,std::size_t c,std::size_t){
            auto p=h.project(x,y,c==0?2.f:-3.f);
            return i==2?PointF(p.X-1,p.Y-(c==0?1.f:0.f)):p;
        });
        svg_asset::strokePath(g,stem,asset->layers[i]);
    }
    g.Restore(seated);
}

inline void fishBack(Graphics& g,const HeadSurface& h){
    static constexpr auto* asset=svg_asset::compiled::find("accessories/fish-hood-back");
    static_assert(asset && asset->count==3 && asset->layers[0].count==6 &&
        asset->layers[1].count==2 && asset->layers[2].count==7,"fish SVG rig mismatch");
    constexpr float tail[][3]={{-13,0,0},{-15,-20,-22},{-25,-19,-17},{-15,-19,-19},{-15,-10,-10}};
    constexpr float seam[][3]={{-9,0,0},{-12,-16,-19}};
    constexpr float body[][3]={{3,0,0},{6,-5,-7},{-12,-12,-10},{-8,-5,-2},{22,21,13},{14,6,3}};
    const float sway=std::clamp(-h.pose.yaw.velocity*2.4f+h.pose.pitch.velocity,-9.f,9.f);
    svg_asset::renderProjected(g,*asset,[&](std::size_t layer,std::size_t c,std::size_t v,float x,float y){
        if((layer==0 && ((c==1 && v>0) || c==2 || c==3 || (c==4 && v==0))) ||
           (layer==1 && c==1 && v>0))y+=sway;
        return h.project(x,y,layer==0?tail[c][v]:(layer==1?seam[c][v]:body[c][v]));
    });
}

// Round stuffed snout. Its eye and gill sit on the curved surface, including
// when the head turns far enough for the cat's nearer ear to hide the snout.
inline void fishSnout(Graphics& g,const HeadSurface& h,bool front){
    static constexpr auto* asset=svg_asset::compiled::find("accessories/fish-snout");
    static_assert(asset && asset->count==5,"fish snout SVG layer mismatch");
    const auto* layers=asset->layers;
    const float radius=layers[0].ellipse[2],ry=layers[0].ellipse[3];
    const float cx=layers[0].ellipse[0],cy=layers[0].ellipse[1];
    auto center=h.project(cx,cy,18);
    const float noseX=radius*h.sx,noseY=ry*h.syScale,inkY=radius*h.syScale;
    float depth=18*h.cy+84*h.sy;
    if(front && depth<=-radius)return;
    auto state=g.Save();
    if(front && depth<0){
        float visible=std::sqrt(std::max(0.f,1-depth*depth/(radius*radius)));
        GraphicsPath nearCap;nearCap.AddArc(center.X-noseX*visible,center.Y-inkY*visible,
                                           2*noseX*visible,2*inkY*visible,0,360);nearCap.CloseFigure();
        g.SetClip(&nearCap,CombineModeIntersect);
    }
    oval(g,layers[0].fill,center.X-noseX,center.Y-noseY,2*noseX,2*noseY);
    // Carry the outer ink around the nose only; the cheek flows into the hood.
    // The round piping follows the stuffed muzzle radius around the shorter oval face patch.
    GraphicsPath nose;nose.AddArc(center.X-noseX,center.Y-inkY,2*noseX,2*inkY,83.f,192.f);
    Pen noseInk(rgb(furOutline),2.3f);g.DrawPath(&noseInk,&nose);
    auto patch=[&](float angle,float y,float offset){
        float r=std::sqrt(std::max(0.f,1-y*y/(ry*ry)))*(radius+offset);
        return h.project(cx+r*std::sin(angle),cy+y,18+r*std::cos(angle));
    };
    // A painted disk foreshortens with its local surface normal.
    auto disk=[&](const svg_asset::Layer& layer,float inset){
        std::array<PointF,36> ring{};
        for(size_t i=0;i<ring.size();++i){
            float t=i*6.2831853f/ring.size();
            ring[i]=patch(layer.ellipse[0]+layer.ellipse[2]*std::cos(t),layer.ellipse[1]+layer.ellipse[3]*std::sin(t),inset);
        }
        SolidBrush fill(rgb(layer.fill));g.FillPolygon(&fill,ring.data(),int(ring.size()));
    };
    disk(layers[1],.3f);disk(layers[2],.5f);disk(layers[3],.75f);
    svg_asset::renderProjected(g,{asset->name,layers+4,1},[&](std::size_t,std::size_t,std::size_t,float a,float y){
        return patch(a,y,0);
    });
    g.Restore(state);
}

inline void fishBand(Graphics& g,const HeadSurface& h,bool front){
    static constexpr auto* asset=svg_asset::compiled::find("accessories/fish-band");
    static_assert(asset && asset->count==4,"fish band SVG layer mismatch");
    const auto* layers=asset->layers;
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
    svg_asset::fillPath(g,band,layers[0]);
    Pen piping(rgb(layers[1].stroke),layers[1].width);g.DrawLines(&piping,outline.data(),samples);
    Pen hemThread(rgb(layers[2].stroke),layers[2].width);g.DrawLines(&hemThread,hem.data(),samples);
    auto state=g.Save();g.SetClip(&band,CombineModeIntersect);
    for(int i=-3;i<=3;++i){
        float a=i*.30f;
        if(a<first || a>last)continue;
        svg_asset::renderProjected(g,{asset->name,layers+3,1},[&](std::size_t,std::size_t,std::size_t,float u,float y){
            return fabric(a+u,y,3);
        });
    }
    g.Restore(state);
}

inline constexpr auto* coneAsset=svg_asset::compiled::find("accessories/recovery-cone");
static_assert(coneAsset && coneAsset->count==7,"recovery cone SVG layer mismatch");
struct ConeRings {
    static constexpr int count=64;
    std::array<PointF,count> lip{},neck{};
    explicit ConeRings(const HeadSurface& h){
        // Use the same cheek tangent, jaw extension, and head roll as the face.
        float width=std::hypot(h.cy,72.f/82.f*h.sy);
        float jaw=22.f*std::max(0.f,h.sp);
        for(int i=0;i<count;++i){
            float a=i*6.2831853f/count,c=std::cos(a),s=std::sin(a);
            const auto& top=coneAsset->layers[0].ellipse;const auto& bottom=coneAsset->layers[1].ellipse;
            lip[i]=h.place(top[2]*width*c+5*h.sy,top[1]-eyeY+top[3]*s+jaw+4*h.sp*s-4*h.sy*c);
            neck[i]=h.place(bottom[2]*width*c-4*h.sy,bottom[1]-eyeY+bottom[3]*s+jaw-2*h.sy*c);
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
        const auto& plastic=coneAsset->layers[front?1:0];
        if(!front && nearArc)g.SetClip(&opening,CombineModeIntersect);
        svg_asset::fillPath(g,wall,plastic);
        if(!front && nearArc){g.Restore(shell);continue;}
        Pen binding(rgb(coneAsset->layers[4].stroke),coneAsset->layers[4].width);g.DrawLines(&binding,inner.data(),n);
        if(front){
            // Two pearl snaps on the overlapping strip of plastic.
            int k=n/3;
            auto a=outer[k],b=inner[n-1-k];
            for(float t:{.35f,.67f}){
                float x=a.X+(b.X-a.X)*t,y=a.Y+(b.Y-a.Y)*t;
                auto snap=g.Save();g.TranslateTransform(x,y);
                svg_asset::render(g,{coneAsset->name,coneAsset->layers+2,2});
                g.Restore(snap);
            }
        }
        g.Restore(shell);
        const auto& trimStyle=coneAsset->layers[front?6:5];
        Pen trim(rgb(trimStyle.stroke),trimStyle.width);
        trim.SetStartCap(LineCapRound);trim.SetEndCap(LineCapRound);
        g.DrawLines(&trim,outer.data(),n);
    }
}


inline void regionalHood(Graphics& g,const HeadSurface& h,ItemMask item){
    static constexpr auto* scallion=svg_asset::compiled::find("accessories/scallion-hood");
    static constexpr auto* chili=svg_asset::compiled::find("accessories/chili-crown");
    static constexpr auto* crab=svg_asset::compiled::find("accessories/crab-crown");
    static_assert(scallion && chili && crab,"regional accessory SVG missing");
    const auto* asset=item&scallionHood?scallion:(item&chiliCrown?chili:(item&crabCrown?crab:nullptr));
    if(!asset)return;
    svg_asset::renderProjected(g,*asset,[&](std::size_t layer,std::size_t,std::size_t,float x,float y){
        const float depth=asset==chili && layer==1?25.f:asset==crab && layer+1==asset->count?27.f:22.f;
        return h.project(x,y,depth);
    });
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

inline void paw(Graphics& g, PointF grip, PointF shoulder, int side, bool orange,const character::Skin& skin=character::active()) {
    const auto& material=skin.paints[side<0?character::armFillL:character::armFillR]->layers[0];
    const auto* outlineArt=skin.paints[side<0?character::armInkL:character::armInkR];
    const auto* wristArt=skin.paints[side<0?character::wristL:character::wristR];
    const float dx=grip.X-shoulder.X,dy=grip.Y-shoulder.Y;
    const float distance=std::hypot(dx,dy);
    float slack=std::clamp((82.f-distance)/50.f,0.f,1.f);
    slack=slack*slack*(3.f-2.f*slack);
    const float bend=slack*std::min(24.f,distance*.42f)/std::max(1.f,distance);
    const PointF elbow{shoulder.X+dx*.53f+dy*bend,shoulder.Y+dy*.53f-dx*bend+3.f};

    // Bind the SVG's x=0 shoulder and x=60 grip to the moving arm.
    // Control handles beyond either joint follow its tangent to round the caps.
    auto pose=[&](float x,float y){
        const float t=std::clamp(x/60.f,0.f,1.f),u=1.f-t;
        const PointF center{u*u*shoulder.X+2*u*t*elbow.X+t*t*grip.X,
                            u*u*shoulder.Y+2*u*t*elbow.Y+t*t*grip.Y};
        const float tx=u*(elbow.X-shoulder.X)+t*(grip.X-elbow.X);
        const float ty=u*(elbow.Y-shoulder.Y)+t*(grip.Y-elbow.Y);
        const float norm=std::max(.01f,std::hypot(tx,ty));
        const PointF tangent{tx/norm,ty/norm};
        const float beyond=x-std::clamp(x,0.f,60.f);
        const PointF surface{center.X-tangent.Y*y,center.Y+tangent.X*y};
        return surface+PointF(tangent.X*beyond,tangent.Y*beyond);
    };
    GraphicsPath coat;
    svg_asset::appendPath(coat,material,pose);

    // Blend the moving shoulder into its body over nine drawing units.
    const float invLength=1.f/std::max(1.f,distance);
    PointF padding{20.f*dx*invLength,20.f*dy*invLength};
    const unsigned color=material.fillFor(orange);
    const Color clear=rgb(color,0),solid=rgb(color,BYTE(255*material.fillOpacity));
    LinearGradientBrush fill(shoulder-padding,grip+padding,clear,solid);
    Color colors[]={clear,clear,solid,solid};
    const float span=distance+40.f;
    REAL stops[]={0,20.f/span,29.f/span,1};
    fill.SetInterpolationColors(colors,stops,4);
    g.FillPath(&fill,&coat);
    skinPaint(g,outlineArt,pose,orange);
    skinPaint(g,wristArt,pose,orange);
}

inline void draw(Graphics& g, const Game& game, const Motion& m,NoodleVisuals* noodles=nullptr,const character::Skin& skin=character::active()) {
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
    const HeadSurface head(m,skin);
    GraphicsPath face;
    head.outline(face);
    const auto bracing=g.Save();
    const float brace=m.bracePulse();
    Matrix bodyPose;
    bodyPose.Translate(skin.points[character::seat].x,skin.points[character::seat].y);
    bodyPose.Scale(1.f+.022f*brace,1.f-.033f*brace);
    bodyPose.Translate(-skin.points[character::seat].x,-skin.points[character::seat].y);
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
            static constexpr auto* drop=svg_asset::compiled::find("effects/sweat-drop");
            static_assert(drop,"sweat drop SVG missing");
            svg_asset::render(g,*drop);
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

    const int wokAppearance=game.equipped&agedWok?2:(game.equipped&creamWok?1:0);
    const Bowl bowl(m,wokAppearance);
    PointF handle=bowl.handlePoint(1.45f);
    const auto pose=m.wokPose();
    Matrix panPose;
    panPose.Translate(pose.center.x,pose.center.y);
    panPose.Rotate(pose.angle*57.2957795f);
    panPose.Translate(-190,-218);
    panPose.TransformPoints(&handle,1);
    const auto pot=g.Save();
    g.MultiplyTransform(&panPose);
    wokInterior(g,bowl,wokAppearance);
    g.Restore(pot);
    rice(g,m,game,FoodLayer::inWok,noodles);
    const auto front=g.Save();
    g.MultiplyTransform(&panPose);
    wokFront(g,bowl,wokAppearance);
    g.Restore(front);
    const float x=pose.center.x;
    const float y=pose.center.y+28;

    const float shoulderShift=m.cat.lean.value*.25f;
    auto shoulder=[&](character::Anchor a){
        const auto at=skin.points[a];
        return PointF{faceX+(at.x-faceX)/.92f+shoulderShift,218.f+(at.y-240.f)/.92f};
    };
    PointF leftRoot=shoulder(character::shoulderL),rightRoot=shoulder(character::shoulderR);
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
    paw(g,handle,leftRoot,-1,game.equipped & 8,skin);
    paw(g,rightGrip,rightRoot,1,game.equipped & 8,skin);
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
                static constexpr auto* asset=svg_asset::compiled::find("effects/receipt-sparkle");
                static_assert(asset,"sparkle SVG missing");
                g.ScaleTransform(radius,radius);
                svg_asset::renderPaint(g,*asset,BYTE(255*(1-t)),[&](std::size_t,unsigned c){return n%2?0xFFF3CBu:c;});
                g.Restore(sparkle);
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
