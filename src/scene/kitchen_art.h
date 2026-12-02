#pragma once
#include "food_art.h"
#include "layout.h"

namespace art {
inline constexpr float trayPieceScale(int id){return id==salt?1.63f:1.34f;}
inline float kitchenPieceScale(int id){
    // Soy is portioned by the 7.6-unit spoon bowl; its droplet sprite is 6.6 units wide.
    const float local=needsSpoon(id)?7.6f/6.6f:trayPieceScale(id);
    return trayScale(id)*local;
}

inline void morsel(Graphics& g,int kind,float x,float y,float size,float angle=0,BYTE alpha=255){
    ScopedGraphicsState state(g);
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
}

inline void spoon(Graphics& g,float x,float y,float tilt,bool full,float scale=1.f,unsigned filling=0x69402A,int kind=-1){
    ScopedGraphicsState state(g);
    g.TranslateTransform(x,y);g.RotateTransform(tilt);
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
}

inline void tray(Graphics& g,const TrayPlacement& placement,int id,bool selected,bool spoonInside=true,float nudge=0,int chance=80){
    ScopedGraphicsState state(g);
    g.TranslateTransform(placement.center.x,placement.center.y);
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
    {
        ScopedGraphicsState contents(g);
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
    }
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
        {
            ScopedGraphicsState clip(g);
            g.SetClip(&body,CombineModeIntersect);
            svg_asset::fillPath(g,side,layers[1]);
        }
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
    ScopedGraphicsState front(g);
    g.SetClip(RectF(-66,12,132,25),CombineModeIntersect);
    wall();
    svg_asset::fillPath(g,lip,layers[2]);
    Pen rim(rgb(layers[2].stroke),layers[2].width);g.DrawPath(&rim,&lip);
    svg_asset::render(g,{box->name,layers+5,1});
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
    ScopedGraphicsState state(g);
    if(appearance==2)g.ScaleTransform(1.18f,1.f);
    svg_asset::render(g,*(appearance==1?wood:(appearance==2?wide:steel)));
}
}
