#pragma once
#include "food_art.h"
#include "layout.h"

namespace art {
inline float trayPieceScale(int id){return trayScale(id)<1.4f?1.63f:1.34f;}
inline float ingredientPieceScale(int id){
    // Soy is portioned by the 7.6-unit spoon bowl; its droplet sprite is 6.6 units wide.
    const float local=needsSpoon(id)?7.6f/6.6f:trayPieceScale(id);
    return trayScale(id)*local;
}
inline float kitchenPieceScale(int id){
    return ingredientPieceScale(id)*ingredient(id).displayScale;
}
inline constexpr std::string_view beefCubeId="core:staple/beef-cube";
inline constexpr float foamBoxBackHalfWidth=49.f;

// Enlarge skins and side mains to suit the wok, with a smaller scale for beef cubes.
inline float staplePieceScale(const plugins::Entry& entry){
    if(entry.id==beefCubeId)return 2.4f*.8f;
    return entry.stapleKind!=0?2.4f:1.f;
}

inline void morsel(Graphics& g,int kind,float x,float y,float size,float angle=0,BYTE alpha=255){
    ScopedGraphicsState state(g);
    g.TranslateTransform(x,y);g.RotateTransform(angle);g.ScaleTransform(size,size);
    if(kind>=0&&kind<ingredientCount())image(g,ingredient(kind).art,alpha,8);
}

inline void spoon(Graphics& g,float x,float y,float tilt,bool full,float scale=1.f,unsigned filling=0x69402A,int kind=-1){
    ScopedGraphicsState state(g);
    g.TranslateTransform(x,y);g.RotateTransform(tilt);
    g.ScaleTransform(scale,scale);
    const auto& art=kind>=0&&ingredient(kind).spoon?ingredient(kind).spoon:plugins::content().prop(plugins::Prop::spoon);
    if(!art.svg){image(g,art,255,52);return;}
    auto asset=art.svg.get();
    svg_asset::renderPaint(g,*asset,255,[&](std::size_t i,unsigned color){return i==3 && full?filling:color;});
}

inline void tray(Graphics& g,const TrayPlacement& placement,int id,bool selected,bool spoonInside=true,float nudge=0,int chance=80){
    ScopedGraphicsState state(g);
    g.TranslateTransform(placement.center.x,placement.center.y);
    g.ScaleTransform(placement.mirrored?-placement.scale:placement.scale,placement.scale);
    // Long and short edges lie on opposite 30-degree axes.
    PointF hull[std::size(trayHull)];
    for(size_t i=0;i<std::size(trayHull);++i)hull[i]={trayHull[i].x,trayHull[i].y};
    const auto* trayAsset=trayArt();
    const auto* layers=trayAsset->layers;
    const auto& vertex=layers[1].commands[3].p;
    const PointF corner{vertex[0],vertex[1]};
    auto paint=[&](int i){svg_asset::render(g,{trayAsset->name,layers+i,1});};
    auto recolor=[&](int i,unsigned c){svg_asset::renderPaint(g,{trayAsset->name,layers+i,1},255,
        [=](std::size_t,unsigned){return c;});};
    if(ingredient(id).tray){
        image(g,ingredient(id).tray,255,60);
        if(needsSpoon(id) && spoonInside)spoon(g,3,3,-10,true,1,ingredient(id).color,id);
        if(selected){paint(14);recolor(15,biasColor(chance));}
        return;
    }
    paint(1);
    if(ingredient(id).price>=95)paint(2);
    GraphicsPath edges;
    edges.AddPolygon(hull,int(std::size(hull)));
    {
        ScopedGraphicsState contents(g);
        g.SetClip(&edges,CombineModeIntersect);
        if(nudge)g.TranslateTransform(nudge*.7f,-nudge*.8f);
        if(isWet(id)){
            recolor(3,ingredient(id).color);paint(10);
            if(ingredient(id).wet!=plugins::Wet::liquid)
                for(int n=0;n<4;++n)morsel(g,id,-12.f+n*7,1.f+n*2,1.05f,n*31.f);
        } else {
            // Contents remain visible below the lip through the front plastic wall.
            recolor(4,ingredient(id).color);recolor(5,ingredient(id).color);
            // Irregular clusters leave enough room to read the shape of each ingredient.
            static constexpr kitchen::Vec pieces[]={{-12,-4},{0,1},{9,-5},{-5,5},{13,2},{-8,-6},{2,-6},{7,5}};
            const int count=ingredient(id).sparse?5:8;
            for(int n=0;n<count;++n){
                auto p=pieces[n];
                float twist=ingredient(id).egg?14.f+((n*17)%27):float((id*19+n*53)%115)-55.f;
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
    if(needsSpoon(id) && spoonInside)spoon(g,3,3,-10,true,1,ingredient(id).color,id);
    if(ingredient(id).mark){
        const unsigned mark=ingredient(id).mark;
        recolor(11,mark);
    }
    if(ingredient(id).price>=95){paint(12);paint(13);}
    if(selected){
        paint(14);recolor(15,biasColor(chance));
    }
}

inline void trayMorsel(Graphics& g,const plugins::Image& food,kitchen::Vec at,
                       float size,float angle,float depth,float thickness,float light){
    constexpr float radians=.0174532925f;
    const float c=std::cos(angle*radians)*size,s=std::sin(angle*radians)*size;
    auto project=[&](float x,float y){
        return PointF(at.x+x*c-y*s,at.y+(x*s+y*c)*depth);
    };
    if(!food.svg){
        ScopedGraphicsState state(g);
        g.TranslateTransform(at.x,at.y);
        g.ScaleTransform(1.f,depth);
        g.RotateTransform(angle);
        g.ScaleTransform(size,size);
        image(g,food,255,8);
        return;
    }
    static const auto circle=[]{
        std::array<PointF,24> points;
        for(size_t i=0;i<points.size();++i){
            const float a=float(i)*6.2831853f/float(points.size());
            points[i]={std::cos(a),std::sin(a)};
        }
        return points;
    }();
    const auto& svg=*food.svg;
    auto paint=[&](float offset){
        auto map=[&](float x,float y){
            auto point=project(x,y);
            point.Y+=offset;
            return point;
        };
        for(size_t i=0;i<svg.count;++i){
            auto layer=svg.layers[i];
            if(offset>0.f){
                if(layer.fill!=svg_asset::none)layer.fill=riceTint(layer.fill,0x38281B,.27f);
                if(layer.stroke!=svg_asset::none)layer.stroke=riceTint(layer.stroke,0x38281B,.27f);
                // Carry the silhouette and open strokes through the side, without duplicating detail marks.
                if(i && layer.fill==svg_asset::none)continue;
            }else if(layer.fill!=svg_asset::none){
                layer.fill=light<0.f?riceTint(layer.fill,0x38281B,-light):riceTint(layer.fill,0xFFF3CE,light);
            }
            if(layer.ellipse[2]<=0.f){
                svg_asset::render(g,{svg.name,&layer,1},255,map);
                continue;
            }
            const auto& e=layer.ellipse;
            std::array<PointF,circle.size()> ring;
            for(size_t j=0;j<ring.size();++j)
                ring[j]=map(e[0]+e[2]*circle[j].X,e[1]+e[3]*circle[j].Y);
            GraphicsPath outline;
            outline.AddPolygon(ring.data(),int(ring.size()));
            svg_asset::fillPath(g,outline,layer);
            svg_asset::strokePath(g,outline,layer);
        }
    };
    if(thickness>0.f)paint(thickness);
    paint(0.f);
}

struct TraySettle {
    static constexpr double duration=.46;
    double started=0;
    bool twoPieces=false;

    float lift(double now,int layer,int index,int count,int topCount) const {
        const bool top=layer==3 && index==count-1;
        const bool upper=twoPieces && layer==2 && index==count-topCount-1;
        if(!top && !upper)return 0.f;
        const float elapsed=float(now-started)-(top?0.f:.08f);
        if(elapsed<0.f || elapsed>=.38f)return 0.f;
        const float taper=std::min(1.f,(.38f-elapsed)/.09f);
        const float amplitude=layer==3?2.8f:layer>0?1.7f:.8f;
        return -amplitude*std::exp(-8.f*elapsed)*std::cos(16.f*elapsed)*taper;
    }
};

inline void brickTray(Graphics& g,const TrayPosition& position,int id,bool biased,int chance,
                      bool spoonInside=true,float nudge=0,bool selected=false,bool invalid=false,
                      std::uint32_t arrangement=0,const TraySettle* settle=nullptr,double now=0,
                      kitchen::Vec drawOffset={}){
    // The layout editor keeps grid positions integral for hit testing and saves, but paints the
    // sub-grid remainder of the pointer drag here so the tray tracks the cursor continuously.
    // Only the drawing shifts; placement, painter order and the ingredient pile stay on the grid.
    auto faces=trayFaces(position);
    for(auto& face:faces)for(auto& point:face)point=point+drawOffset;
    auto path=[](GraphicsPath& out,const TrayFace& face){
        PointF points[4];
        for(int n=0;n<4;++n)points[n]={face[n].x,face[n].y};
        out.AddPolygon(points,4);
    };
    const auto center=(faces[0][0]+faces[0][2])*.5f;
    Pen edge(rgb(invalid?0xB85042:selected?0x8C7443:0x67716C),selected?1.7f:1.05f);
    edge.SetLineJoin(LineJoinRound);
    const auto& food=ingredient(id);
    const bool wet=isWet(id);
    // Pale teal plastic, nudged towards the ingredient so neighbouring boxes stay distinct.
    // The alphas follow `ingredient-tray.svg`: the sheet over the opening stays nearly opaque
    // while the two near walls sit around half, so each wall carries the ingredient's hue and
    // the room behind it instead of being a flat panel.
    const unsigned plastic[]={riceTint(0xE6F1EA,food.color,.12f),riceTint(0xC9DBD7,food.color,.12f),
                              riceTint(0xA8C4C2,food.color,.12f)};
    const unsigned bed=wet?food.color:riceTint(0xC9C1A2,food.color,.24f);
    {
        GraphicsPath face;path(face,faces[0]);
        SolidBrush fill(rgb(plastic[0],205));g.FillPath(&fill,&face);
        g.DrawPath(&edge,&face);
    }
    TrayFace interior=faces[0];
    for(auto& point:interior)point=center+(point-center)*.83f;
    GraphicsPath lip;path(lip,interior);
    SolidBrush contents(rgb(bed));
    g.FillPath(&contents,&lip);
    {
        ScopedGraphicsState clip(g);
        {
            ScopedGraphicsState floorClip(g);
            g.SetClip(&lip,CombineModeIntersect);
            if(!wet){
                // The visible floor sits below the back rim.
                auto floor=interior;
                for(auto& point:floor)point.y+=2.2f;
                GraphicsPath base;path(base,floor);
                SolidBrush fill(rgb(riceTint(0xDBD2B5,food.color,.24f)));g.FillPath(&fill,&base);
            }
        }
        if(!wet || food.wet!=plugins::Wet::liquid){
            ScopedGraphicsState pileClip(g);
            // Leave open air above the back rim. The two front edges still mask the low pieces.
            const float ceiling=faces[0][0].y-20.f;
            const auto left=interior[3],right=interior[1],front=interior[2];
            const PointF opening[]={{left.x,ceiling},{right.x,ceiling},{right.x,right.y},
                                    {front.x,front.y},{left.x,left.y}};
            GraphicsPath pileArea;
            pileArea.AddPolygon(opening,5);
            g.SetClip(&pileArea,CombineModeIntersect);
            const auto u=interior[1]-interior[0],v=interior[3]-interior[0];
            const float depth=u.y/u.x;
            const float size=wet?1.12f:kitchenPieceScale(id);
            const std::array<int,4> layers=wet?std::array{8,6,4,2}:food.sparse?std::array{7,5,3,1}:std::array{10,7,5,2};
            struct Piece {kitchen::Vec at;float twist,lift;int layer,index;};
            std::array<Piece,24> pieces{};
            int count=0;
            // Hash the pickup counter separately from the physics and ingredient random streams.
            auto scatter=[&](int sample,int axis){
                if(!arrangement)return 0.f;
                std::uint32_t hash=arrangement*0x9e3779b9u+std::uint32_t(sample*3+axis+1)*0x85ebca6bu;
                hash=(hash^(hash>>16))*0x7feb352du;
                hash=(hash^(hash>>15))*0x846ca68bu;
                return 2.f*float((hash^(hash>>16))&255)/255.f-1.f;
            };
            const kitchen::Vec center{.5f,.5f};
            std::array<kitchen::Vec,24> feet{};
            const float phase=2.399963f+scatter(0,2)*1.5f;
            const float peak=2.4f*(wet?2.5f:food.sparse?2.f:3.f);
            constexpr float baseSpread=.34f;
            int supportStart=0;
            for(int level=0;level<int(layers.size());++level){
                const int layerStart=count;
                for(int i=0;i<layers[level];++i){
                    const float angle=phase+float(count)*2.399963f;
                    const kitchen::Vec around{std::cos(angle),std::sin(angle)};
                    // Each ring tapers inward. Its lower neighbours support the pieces on its slope.
                    const float spread=baseSpread-.07f*level;
                    const float ring=spread*std::sqrt((float(i)+.65f)/float(layers[level]));
                    auto fromCenter=around*ring;
                    if(level>0){
                        const int below=layers[level-1];
                        const int support=supportStart+int((std::uint32_t(i*below/layers[level])+arrangement)%below);
                        const float gap=.07f+.02f*scatter(count,1);
                        const auto resting=(feet[support]-center)*.72f+around*gap;
                        fromCenter=fromCenter*.52f+resting*.48f;
                    }
                    fromCenter=fromCenter+kitchen::Vec{scatter(count,0)*.022f,scatter(count,1)*.022f};
                    fromCenter=fromCenter.limited(spread);
                    const auto position=center+fromCenter;
                    feet[count]=position;
                    const auto at=interior[0]+u*position.x+v*position.y+kitchen::Vec{nudge*.4f,2.2f};
                    // Sample a rounded height field. Lower pieces are embedded in the mound,
                    // while the last layer traces the top of the same curved surface.
                    const float d=std::min(1.f,fromCenter.length()/baseSpread);
                    const float lift=std::max(0.f,peak*(1.f-d*d)-1.55f*(3-level));
                    pieces[count]={at,float((id*19+count*47)%95)-45.f+20.f*scatter(count,2),lift,level,count};
                    ++count;
                }
                supportStart=layerStart;
            }
            std::sort(pieces.begin(),pieces.begin()+count,[](const Piece& a,const Piece& b){
                return a.layer==b.layer?a.at.y<b.at.y:a.layer<b.layer;
            });
            const float radius=std::clamp(size*food.art.box[2]*.16f,2.1f,5.6f);
            for(int i=0;i<count;++i){
                const auto& p=pieces[i];
                const float shadow=radius*(1.f-.16f*p.layer);
                const float y=p.at.y-p.lift+.48f*p.layer;
                if(!wet || p.layer){
                    const float below=p.layer?std::min(p.lift,1.6f):p.lift;
                    oval(g,0x53452F,p.at.x-shadow,y+below+.65f,shadow*2.f,shadow*.48f,BYTE(32+10*p.layer));
                }
                const float offset=settle?settle->lift(now,p.layer,p.index,count,layers.back()):0.f;
                // Light catches the crest and the overlapping faces are darker towards the base.
                const float light=.24f*(p.lift/peak)-.10f+.022f*(p.index%3);
                const float slope=depth+.06f*p.layer;
                trayMorsel(g,food.art,{p.at.x,y+offset},size*(1.f+.03f*p.layer),p.twist,
                           slope,1.15f+.22f*p.layer,light);
            }
        }
        if(!wet){
            const PointF rim[]={{interior[3].x,interior[3].y},{interior[2].x,interior[2].y},
                                {interior[1].x,interior[1].y}};
            Pen front(rgb(plastic[0],142),1.8f);
            front.SetLineJoin(LineJoinRound);
            g.DrawLines(&front,rim,3);
        }
    }
    // The two near walls are painted last. The bed carries on down behind them, so the sheet
    // reads as plastic you look through: the wall takes the ingredient's hue instead of being
    // a solid panel, which is what `tray()` shows in the purchase screen.
    for(int f:{1,2}){
        const auto& side=faces[f];
        GraphicsPath face;path(face,side);
        SolidBrush behind(rgb(riceTint(0xC9C1A2,food.color,.82f),235));
        g.FillPath(&behind,&face);
        SolidBrush fill(rgb(plastic[f],f==1?118:132));g.FillPath(&fill,&face);
        g.DrawPath(&edge,&face);
        // A soft highlight across the sheet, as on the authored tray.
        const auto from=side[0]+(side[1]-side[0])*.14f+(side[3]-side[0])*.38f;
        const auto to=side[0]+(side[1]-side[0])*(f==1?.86f:.74f)+(side[3]-side[0])*.38f;
        Pen glaze(rgb(0xF4FFF7,f==1?108:94),1.1f);
        glaze.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawLine(&glaze,PointF{from.x,from.y},PointF{to.x,to.y});
    }
    if(needsSpoon(id)&&spoonInside)spoon(g,center.x,center.y-1,position.flipped?8.f:-20.f,true,.54f,food.color,id);
    if(biased){
        const auto& side=faces[position.flipped?2:1];
        const auto at=(side[0]+side[2])*.5f;
        oval(g,0xF6EFDF,at.x-5,at.y-5,10,10);
        oval(g,biasColor(chance),at.x-4,at.y-4,8,8);
        oval(g,0xFFF9EF,at.x-2.5f,at.y-2.7f,2.4f,1.7f);
    }
}

using kitchen::sprinklePieces;
using kitchen::ToppingPile;

using kitchen::bottomRow;
inline float portionPhase(const PortionBag& portions,const Staples& staples){
    // Keep a dish's placement steady across frames and vary it with the recipe.
    std::uint32_t hash=2166136261u;
    for(int base:staples.items)hash=(hash^std::uint32_t(base))*16777619u;
    for(int amount:portions)hash=(hash^std::uint32_t(amount))*16777619u;
    return float(hash%4096)*6.2831853f/4096.f;
}

struct DishHeap {
    float width,height,foot,phase;
    // `narrow` squeezes the heap sideways for a container that is not as wide as the box. The
    // food has to go somewhere, so a narrower heap stands taller instead of spreading out.
    explicit DishHeap(long long count,float narrow=1.f){
        const float volume=std::cbrt(float(std::clamp(count,0LL,static_cast<long long>(ToppingPile::capacity))));
        width=(49+std::min(7.f,volume*.8f))*narrow;
        foot=13+std::min(4.f,volume*.36f);
        height=(21+std::min(35.f,volume*4.1f))/narrow;
        phase=float(count%37)*.071f;
    }
    PointF point(int index,float fill=1) const {
        const float unit=std::fmod((index+.5f)*.4142135624f,1.f);
        return point(index,fill,unit);
    }
    PointF point(int index,float fill,float unit) const {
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

inline const plugins::Image& sceneProp(const char* id){
    static const plugins::Image none;
    const auto& registry=plugins::content();
    const auto h=registry.find(id);
    return h==plugins::invalid?none:registry[h].art;
}

// The soup bowl is authored on a 360x310 canvas while the foam box is 132 units wide.
inline constexpr float soupScale=132.f/360.f;
inline constexpr float soupCenterX=180.f,soupCenterY=155.f;

// A heap of food may rise over the back rim, but it can never show below the front wall.
inline void soupFrontWall(GraphicsPath& path){
    path.AddBezier(22,81,21,114,92,143,181,142);
    path.AddBezier(181,142,269,141,340,115,338,80);
    path.AddLine(338,80,338,-400);path.AddLine(338,-400,22,-400);path.AddLine(22,-400,22,81);
    path.CloseFigure();
}
// The broth's own volume seen through the glass: its surface plus the body below it. Food
// that sits in the soup is clipped to this, so nothing shows outside the liquid.
inline void soupBody(GraphicsPath& path){
    path.AddBezier(48,97,60,78,114,63,178,63);
    path.AddBezier(178,63,243,62,296,76,311,96);
    path.AddLine(311,96,280,229);
    path.AddBezier(280,229,274,251,233,271,180,271);
    path.AddBezier(180,271,128,271,86,251,80,230);
    path.CloseFigure();
}

// How many pieces the broth holds below its own surface. Grain staples are small enough to
// settle all the way down; a big piece only has room for so many before the rest has to
// come up and float.
inline constexpr int soupStapleSlots=3,soupWrapperSlots=7;

// A piece the broth still holds sits in its body; one the soup can no longer hold comes up
// to the surface. `surface` picks which of the two areas the position is taken from.
inline PointF soupSpot(int index,bool surface,float phase){
    const float unit=std::fmod((index+.5f)*.4142135624f,1.f);
    const float r=std::sqrt(unit)*.9f,angle=index*2.399963f+phase;
    return surface?PointF{180.f+100.f*r*std::cos(angle),102.f+24.f*r*std::sin(angle)}
                  :PointF{180.f+82.f*r*std::cos(angle),180.f+48.f*r*std::sin(angle)};
}

// The width one dumpling has in the wok. Plated pieces are authored at the container's own
// scale, so each one is brought back up to this width on its own instead of stretching a
// picture of the whole plate, which would spread the pieces apart as it grows them.
inline constexpr float kitchenSceneScale=.92f;
inline constexpr float dumplingWidth=48.f*kitchenSceneScale;
inline constexpr float wrapperSkinCanvasWidth=24.f;

// How many egg portions a portion carries. Ten is the amount that turns a dumpling skin into an
// egg dumpling; the dish keeps its slot, only the picture changes.
inline int eggPortions(const PortionBag& p){
    int total=0;
    for(int i=0;i<ingredientCount();++i)
        if(taste::isEgg(i))total+=p[i];
    return total;
}

// Pick the finished skin by cooking method. Egg dumplings share the usual dish slot.
inline const char* platedSkin(int base,bool soup,int egg=0){
    if(taste::isDumplingSkin(base)&&egg>=10)
        return soup?"core:prop/egg-dumpling":"core:prop/egg-dumpling-pan-fried";
    if(taste::isWontonSkin(base))return "core:prop/wonton";
    return soup?"core:prop/boiled-dumplings":"core:prop/pan-fried-dumplings";
}

// One plated piece's own art, so a portion places its pieces itself. `count` is how many
// distinct pieces the plate was drawn with.
struct PlatedFamily {const char* family;int count;};
inline PlatedFamily platedFamily(const char* id){
    const std::string_view key(id);
    // Each egg dumpling was drawn as a single piece, so every piece of the heap reuses it.
    if(key=="core:prop/egg-dumpling")return {"core:prop/egg-dumpling-",1};
    if(key=="core:prop/egg-dumpling-pan-fried")return {"core:prop/egg-dumpling-pan-fried-",1};
    if(key=="core:prop/pan-fried-dumplings")return {"core:prop/pan-fried-dumpling-",5};
    if(key=="core:prop/boiled-dumplings")return {"core:prop/boiled-dumpling-",5};
    if(key=="core:prop/wonton")return {"core:prop/wonton-",5};
    return {nullptr,0};
}

// Rotate the skin on its support plane before projecting the plane into the scene.
struct WrapperPlane {
    float cosSpin,sinSpin,depth,cosBank,sinBank;
    WrapperPlane(float spin,float depth,float bank=0.f)
        : cosSpin(std::cos(spin)),sinSpin(std::sin(spin)),depth(depth),
          cosBank(std::cos(bank)),sinBank(std::sin(bank)) {}
    PointF operator()(float x,float y) const {
        const float across=x*cosSpin-y*sinSpin;
        const float away=(x*sinSpin+y*cosSpin)*depth;
        return {across*cosBank-away*sinBank,across*sinBank+away*cosBank};
    }
};

template<class Map=svg_asset::LocalPoint>
inline RectF wrapperOutline(GraphicsPath& path,const plugins::Image& unit,Map project={}){
    float left=unit.box[2],right=-left,top=unit.box[3],bottom=-top;
    svg_asset::appendPath(path,unit.svg->layers[0],[&](float x,float y){
        const auto at=project(x,y);
        left=std::min(left,at.X);right=std::max(right,at.X);
        top=std::min(top,at.Y);bottom=std::max(bottom,at.Y);
        return at;
    });
    return {left,top,right-left,bottom-top};
}

template<class Map=svg_asset::LocalPoint>
inline void renderWrapper(Graphics& g,const plugins::Image& unit,const PortionBag& p,float blend,int variant,
                          float fry=0.f,bool loose=false,BYTE alpha=255,Map at={}){
    if(!unit.svg)return;
    const float stain=lightStain(p);
    svg_asset::renderPaint(g,*unit.svg,alpha,[&](std::size_t layer,unsigned color){
        if(layer==0)return color;
        const unsigned seasoned=foodTint(riceTint(color,variant%3?0xD7AB78:0xEDD0A1,stain),p,blend);
        return riceTint(seasoned,0xCD8538,fry*.24f);
    },at);
    if(!loose||fry<=0.f)return;
    // The face warms first. The lower edge picks up the darker contact colour later.
    GraphicsPath surface;
    const auto bounds=wrapperOutline(surface,unit,at);
    if(bounds.Height<=.01f)return;
    const float contact=std::max(0.f,2.f*fry-1.f);
    Color colors[]{rgb(0xF1C360,BYTE(alpha*.20f*fry)),rgb(0xF1C360,BYTE(alpha*.34f*fry)),
                   rgb(0xEABA54,BYTE(alpha*.48f*fry)),
                   rgb(riceTint(0xEABA54,0xA65126,contact),BYTE(alpha*.74f*fry))};
    REAL stops[]{0.f,.42f,.75f,1.f};
    LinearGradientBrush toasted(PointF(0,bounds.Y),PointF(0,bounds.Y+bounds.Height),colors[0],colors[3]);
    toasted.SetInterpolationColors(colors,stops,4);
    g.FillPath(&toasted,&surface);
}

// Browning can start in the wok when the settings already determine a fried serving.
inline float wrapperFryProgress(const Game& game){
    const int base=taste::potBase(game.potStaples);
    if(!taste::isDumplingSkin(base)||!game.tosses)return 0.f;
    const bool soup=game.soupOpen();
    const int required=game.alternateSoup&&soup?int(!game.lastDualWasSoup):-1;
    const bool canDrawSoup=game.preferredSlot>=0?taste::stallOf(game.preferredSlot)==1:game.soupChance>0;
    const int slot=taste::choose(game.portions,game.potStaples,false,game.focusedStall,game.dishServings,
                                 game.preferredSlot,soup,canDrawSoup,required);
    return taste::stallOf(slot)==0?std::min(1.f,float(game.tosses)/Game::minimumTosses):0.f;
}

inline float wrapperScale(float filling){return .62f+.55f*std::clamp(filling,0.f,1.f);}

inline float wrapperArtScale(const plugins::Image& unit,float sceneWidth,float sceneScale){
    return sceneWidth/(std::max(1.f,unit.box[2])*sceneScale);
}

inline float wrapperSkinWidth(const plugins::Entry& skin){
    return wrapperSkinCanvasWidth*staplePieceScale(skin)*kitchenSceneScale;
}

struct WrapperServingMotion {
    float bounceAge=-1.f,simmerTime=-1.f,layoutPhase=0.f;

    float offset(int slot,bool submerged) const {
        const float phase=slot*.9f;
        if(simmerTime>=0.f)return (1.3f+.45f*std::sin(phase))*std::sin(simmerTime*3.6f+phase);
        if(bounceAge<0.f || bounceAge>=.76f)return 0.f;
        const float end=std::min(1.f,(.76f-bounceAge)/.13f);
        return (submerged?1.f:2.7f)*std::sin(bounceAge*14.f+phase)*std::exp(-bounceAge*5.f)*end;
    }
};

inline float wrapperServingPhase(double landedAt){
    return float(std::fmod(std::max(0.,landedAt)*1.61803399,6.2831853));
}

inline void platedPieces(Graphics& g,int base,const char* id,const PortionBag& p,float blend,const Game::WrapSizes& sizes,
                         int from,int to,float narrow,float limitX,float phase,float sceneScale,
                         float skinDepth,bool takeaway=false,const WrapperServingMotion& motion={},bool submerged=false){
    const PlatedFamily family=platedFamily(id);
    if(!family.family)return;
    const float fry=std::string_view(id)=="core:prop/pan-fried-dumplings"?1.f:0.f;
    const auto& skin=staple(base);
    // Start with the loose skins so the filled pieces show at the front of a mixed serving.
    const int foldedCount=int(std::count_if(sizes.begin(),sizes.end(),[](float size){return size>0.f;}));
    RectF skinBounds;
    if(foldedCount<Game::wrapperCount && skin.art.svg){
        GraphicsPath outline;
        skinBounds=wrapperOutline(outline,skin.art);
        // Include the outline stroke when arranging the open skins.
        skinBounds.Width+=1.f;
        skinBounds.Height+=1.f;
    }
    struct Piece {
        const plugins::Image* art;
        float size, tilt, halfWidth, halfHeight;
        int slot;
        PointF at;
    };
    std::array<Piece,Game::wrapperCount> placed{};
    int count=0;
    float heights=0.f,widths=0.f;
    for(int position=from;position<to;++position){
        const int slot=(position+foldedCount)%Game::wrapperCount;
        const bool folded=sizes[slot]>0.f;
        const auto& unit=folded
            ? sceneProp((std::string(family.family)+std::to_string(slot%family.count+1)).c_str())
            : skin.art;
        if(!unit.svg)continue;
        const float width=folded?dumplingWidth*wrapperScale(sizes[slot]):wrapperSkinWidth(skin);
        const float size=wrapperArtScale(unit,width,sceneScale);
        const float tilt=float((slot*37)%19)-9.f,radians=tilt*.0174532925f;
        const float sin=std::abs(std::sin(radians)),cos=std::cos(radians);
        const float artWidth=folded?unit.box[2]:skinBounds.Width;
        const float artHeight=folded?unit.box[3]:skinBounds.Height;
        const float halfWidth=size*.5f*(artWidth*cos+artHeight*sin);
        const float halfHeight=size*.5f*(artHeight*cos+artWidth*sin)*(folded?1.f:skinDepth);
        heights+=halfHeight;
        widths+=halfWidth;
        placed[count++]={&unit,size,tilt,halfWidth,halfHeight,slot,{}};
    }
    if(!count)return;
    const float halfSpan=limitX>0.f?limitX:49.f*narrow;
    const float averageHeight=heights/count,averageWidth=widths/count;
    const float ground=takeaway?12.f:submerged?6.f:4.f;
    DishHeap heap(count);
    heap.phase+=phase+motion.layoutPhase;
    heap.foot=count>3?11.f:8.f;
    heap.height=std::min(52.f,.70f*averageHeight*std::sqrt(float(count))*(averageWidth+12.f)/halfSpan+2.45f*count);

    // A piece settles at a low point on the spiral which still leaves room to see its
    // neighbours. Contact allows the edges to overlap while keeping their centres apart.
    for(int i=0;i<count;++i){
        auto& piece=placed[i];
        const float room=std::max(1.f,halfSpan-piece.halfWidth);
        heap.width=room;
        float best=INFINITY;
        for(int sample=0;sample<80;++sample){
            const int index=sample+piece.slot*13;
            const float fill=.15f+.85f*std::fmod((index+.5f)*.61803399f,1.f);
            const auto point=heap.point(index,fill);
            const float x=point.X;
            const float relaxedY=ground-piece.halfHeight*.82f+point.Y-6.f-heap.foot*.22f;
            const float y=submerged?std::clamp(relaxedY,-40.f,1.f-piece.halfHeight*.55f):relaxedY;
            float cost=-y+(i==0?.62f:.045f)*std::abs(x);
            for(int j=0;j<i;++j){
                const auto& other=placed[j];
                const float dx=(x-other.at.X)/(.59f*(piece.halfWidth+other.halfWidth));
                const float dy=(y-other.at.Y)/(.98f*(piece.halfHeight+other.halfHeight));
                const float overlap=std::max(0.f,1.f-std::hypot(dx,dy));
                cost+=390.f*overlap*overlap;
            }
            if(cost<best){best=cost;piece.at={x,y};}
        }
    }
    std::sort(placed.begin(),placed.begin()+count,[](const Piece& a,const Piece& b){return a.at.Y<b.at.Y;});
    for(int i=0;i<count;++i){
        const auto& food=placed[i];
        const auto& unit=*food.art;
        ScopedGraphicsState piece(g);
        g.TranslateTransform(food.at.X,food.at.Y+motion.offset(food.slot,submerged));
        const bool folded=sizes[food.slot]>0.f;
        if(folded)g.RotateTransform(food.tilt);
        g.ScaleTransform(food.size,food.size);
        if(folded){
            g.TranslateTransform(-unit.box[0]-unit.box[2]/2,-unit.box[1]-unit.box[3]/2);
            renderWrapper(g,unit,p,blend,food.slot,fry);
        }else{
            const WrapperPlane project(food.tilt*.0174532925f,skinDepth);
            const float cx=unit.box[0]+unit.box[2]/2,cy=unit.box[1]+unit.box[3]/2;
            renderWrapper(g,unit,p,blend,food.slot,takeaway?1.f:0.f,true,255,
                          [&](float x,float y){return project(x-cx,y-cy);});
        }
    }
}

// One piece of a portion, before it is given a place. `heapIndex` and `fill` place it on a
// dome; `kind` below zero means the portion's own staple rather than a topping.
struct DishItem {int kind,index,heapIndex;float fill;};
inline constexpr int ricePieces=112;

// The pieces a portion shows: its staple first, then the toppings in the order they landed.
inline int dishItems(std::array<DishItem,ricePieces+ToppingPile::capacity>& items,
                     const PortionBag& p,const ToppingPile* live,int albumToppings,bool mound){
    size_t count=0;
    if(mound)
        for(int i=0;i<ricePieces;++i)
            items[count++]={-1,i,i+ToppingPile::capacity+31,i%3?1.f:.55f+.45f*float((i*13)%31)/30};
    if(live){
        const auto first=bottomRow(live->count,ToppingPile::rows)*ToppingPile::perRow;
        const int liveCount=int(live->count-first);
        for(int i=0;i<liveCount;++i)
            items[count++]={live->kind(first+i),i,i,.30f+.70f*float((i*37+19)%101)/100};
    }else{
        // Album portions retain their recorded proportions on the same dome.
        PortionBag drawn{};
        for(int i=0;i<std::clamp(albumToppings,0,96);++i){
            int kind=-1;
            for(int k=0;k<ingredientCount();++k){
                if(!kitchen::stacks(k) || !p[k])continue;
                if(kind<0 || 1LL*p[k]*(2*drawn[kind]+1)>1LL*p[kind]*(2*drawn[k]+1))kind=k;
            }
            if(kind<0)break;
            ++drawn[kind];
            items[count++]={kind,i,i,1.f};
        }
    }
    return int(count);
}

struct SkewerSize {float cubeScale,gap,reach,stickOverhang=0.f;};
inline SkewerSize skewerSize(const plugins::Entry& entry){
    if(entry.id==beefCubeId){
        // The raw and cooked sprites share a silhouette. Leave room for three cubes at
        // the wok scale, with some bamboo showing at both ends.
        const float cube=staplePieceScale(entry);
        return {cube,13.5f*cube,22.f*cube};
    }
    return {17.f/18.f*1.12f,17.f,30.f,5.4f};
}

// One skewer of cooked meat, drawn around its own centre. The stick's art runs corner to
// corner of its own box, so it is turned flat first and the cubes are then laid along it.
// `angle` is the whole skewer's own slant; the cubes keep the stick's line.
inline void skewerPiece(Graphics& g,const plugins::Entry& entry,PointF at,float angle,const PortionBag& p,float piece){
    if(!entry.skewerArt.svg||!entry.servedArt.svg)return;
    const auto size=skewerSize(entry);
    ScopedGraphicsState state(g);
    g.TranslateTransform(at.X,at.Y);
    g.RotateTransform(angle);
    {
        // The stick spans about 23.8 units of its 24-unit box, at roughly -34 degrees.
        ScopedGraphicsState stick(g);
        g.RotateTransform(34.36f);
        const float scale=(size.reach+size.stickOverhang)*2.f/23.8f*piece;
        g.ScaleTransform(scale,scale);
        svg_asset::render(g,*entry.skewerArt.svg,255);
    }
    const float cube=size.cubeScale*piece;
    for(int i=-1;i<=1;++i){
        ScopedGraphicsState meat(g);
        g.TranslateTransform(i*size.gap*piece,0);
        g.ScaleTransform(cube,cube);
        svg_asset::renderPaint(g,*entry.servedArt.svg,255,[&](std::size_t,unsigned color){
            return foodTint(color,p,90);
        });
    }
}

inline void dishPiece(Graphics& g,const DishItem& item,PointF at,const PortionBag& p,
                      const Staples& staples,float piece){
    if(item.kind>=0){
        const float angle=float((item.index*37+item.kind*11)%105)-52;
        morsel(g,item.kind,at.X,at.Y,ingredientPieceScale(item.kind)*1.12f*piece,angle);
    }else{
        const auto part=staplePart(staples,item.index);
        const auto& entry=staple(part.kind);
        // A skewered main leaves the kitchen threaded: one stick carries three cooked
        // pieces, so the box shows a few skewers rather than the wok's loose cubes.
        if(entry.skewered){
            if(part.ordinal%(entry.stride*4))return;
            const float tilt=float((item.index*37)%160)-80.f;
            skewerPiece(g,entry,at,entry.id==beefCubeId?tilt*.3f:tilt,p,piece);
            return;
        }
        if(!stapleVisible(part))return;
        stapleMorsel(g,part.kind,at.X,at.Y,staplePieceScale(entry)*piece,float((item.index*37)%160)-80,p,90,255,item.index,{},true);
    }
}

// The food itself, drawn around the foam box's own origin. `mound` is off for wrapper pots,
// whose silhouette comes from the plated pieces instead. `piece` undoes the container's own
// scale so a piece keeps the size it had in the wok. `limitX` is the half width the container
// can take; a piece is moved inwards until it fits, so nothing spills past the sides.
inline void dishFood(Graphics& g,const PortionBag& p,const ToppingPile* live,const Staples& staples,
                     int albumToppings,bool mound,float piece=1.f,float narrow=1.f,float limitX=0.f,
                     bool mainInFront=false){
    bool seasoned=false;for(int i=0;i<ingredientCount();++i)seasoned|=p[i]>0&&ingredient(i).strength>0&&ingredient(i).wet!=plugins::Wet::oil;
    const auto first=live?bottomRow(live->count,ToppingPile::rows)*ToppingPile::perRow:0;
    const int liveCount=live?int(live->count-first):0;
    bool hasToppings=false;
    for(int k=0;k<ingredientCount();++k)if(kitchen::stacks(k) && p[k])hasToppings=true;
    DishHeap heap(live?liveCount:(mound?(hasToppings?24:0):26),narrow);
    heap.phase+=portionPhase(p,staples);
    const int baseStaple=staplePart(staples,0).kind;
    // A skewered main has no loose heap under it: the sticks are the heap.
    if(mound&&!staple(baseStaple).skewered){
        GraphicsPath shape;heap.outline(shape);
        unsigned baseColor=staple(baseStaple).mound;
        art::shape(g,shape,foodTint(seasoned?riceTint(baseColor,0xD9AE78,.5f):baseColor,p,90),seasoned?0xB78C5C:0xD2B27B,1.3f);
    }
    std::array<DishItem,ricePieces+ToppingPile::capacity> items{};
    const int count=dishItems(items,p,live,albumToppings,mound);
    struct Item {PointF point;int at;};
    std::array<Item,ricePieces+ToppingPile::capacity> placed{};
    for(int i=0;i<count;++i){
        PointF at=heap.point(items[i].heapIndex,items[i].fill);
        if(limitX>0.f){
            // How far the piece reaches either side of its own centre, so it is moved inwards
            // until its own art fits inside the container instead of hanging over the side.
            float half,available=limitX;
            if(items[i].kind>=0)
                half=ingredient(items[i].kind).art.box[2]*ingredientPieceScale(items[i].kind)*1.12f*piece*.5f;
            else{
                const auto& base=staple(staplePart(staples,items[i].index).kind);
                half=base.skewered?skewerSize(base).reach*piece:
                     base.art.box[2]*staplePieceScale(base)*piece*.5f;
                if(base.id==beefCubeId)available=std::min(available,foamBoxBackHalfWidth);
            }
            const float room=std::max(0.f,available-half);
            at.X=std::clamp(at.X,-room,room);
        }
        placed[i]={at,i};
    }
    // Side mains in takeaway boxes keep their shape when toppings fill the box.
    std::stable_sort(placed.begin(),placed.begin()+count,[&](const Item& a,const Item& b){
        if(mainInFront){
            const bool aTopping=items[a.at].kind>=0,bTopping=items[b.at].kind>=0;
            if(aTopping!=bTopping)return aTopping;
        }
        return a.point.Y<b.point.Y;
    });
    for(int i=0;i<count;++i)
        dishPiece(g,items[placed[i].at],placed[i].point,p,staples,piece);
}

// A portion stacked the way the takeaway box stacks it, around the origin of the container's
// food area. The soup pot draws the very same heap, so what boils in the pot is piled exactly
// like what is served: no second set of sizes and no second way of stacking. `narrow` is for a
// container that is not as wide as the box; the heap then stands taller rather than spreading.
// `limitX` is the half width the container can take, so no piece is left hanging past its sides.
inline void boxedFood(Graphics& g,const PortionBag& p,const ToppingPile* live,const Staples& staples,
                      int albumToppings,bool soup,float narrow=1.f,float blend=90.f,float limitX=0.f,
                      const PortionBag* recipeAmounts=nullptr,const Game::WrapSizes& sizes={},float sceneScale=1.f,
                       const WrapperServingMotion& motion={}){
    const int base=taste::potBase(staples);
    if(taste::isWrapper(base)){
        const char* id=platedSkin(base,soup,eggPortions(recipeAmounts?*recipeAmounts:p));
        const float phase=portionPhase(p,staples);
        // The foam box's opening tapers towards its back rim, where the wide pieces overlap it.
        const float wrapperLimit=soup?limitX:std::min(limitX,foamBoxBackHalfWidth);
        dishFood(g,p,live,staples,albumToppings,false,1.f,narrow,limitX);
        platedPieces(g,base,id,p,blend,sizes,0,Game::wrapperCount,narrow,wrapperLimit,phase,sceneScale,soup?.55f:.62f,!soup,motion);
    }else{
        dishFood(g,p,live,staples,albumToppings,true,1.f,narrow,limitX,!soup && taste::isSide(base));
    }
}

// The soup's share of a portion. The first call draws what the broth still holds and the
// second draws what had to come up to the surface, so no piece is painted twice. `piece`
// undoes the bowl's own scale so a piece keeps the size it had in the wok.
inline int wrapperSoupSurfaceCount(int toppings){
    return toppings-(toppings>1?std::max(1,toppings/5):0);
}

inline void soupFood(Graphics& g,const PortionBag& p,const ToppingPile* live,const Staples& staples,
                     int albumToppings,bool mound,bool sunk,float piece){
    std::array<DishItem,ricePieces+ToppingPile::capacity> items{};
    const int count=dishItems(items,p,live,albumToppings,mound);
    struct Item {PointF point;int at;};
    std::array<Item,ricePieces+ToppingPile::capacity> placed{};
    int n=0,staplesSeen=0,toppingsSeen=0,surfaceSeen=0;
    const int floating=mound?0:wrapperSoupSurfaceCount(count);
    const float phase=portionPhase(p,staples);
    DishHeap surfaceHeap(floating);
    const float volume=std::cbrt(float(floating));
    surfaceHeap.phase+=phase;
    surfaceHeap.width=27.f+std::min(19.f,volume*3.5f);
    surfaceHeap.foot=7.f;
    surfaceHeap.height=std::min(34.f,volume*6.2f);
    for(int i=0;i<count;++i){
        const auto& item=items[i];
        const auto part=staplePart(staples,item.index);
        const bool grain=item.kind<0&&staple(part.kind).grain;
        const int slot=item.kind<0?staplesSeen++:toppingsSeen++;
        // Sample across all added colours. Most wrapper toppings sit in the surface pile.
        const bool below=item.kind>=0
            ? (slot+1)*floating/count==slot*floating/count
            : grain||slot<soupStapleSlots;
        const int position=item.kind>=0 && !below?surfaceSeen++:slot;
        if(below!=sunk)continue;
        PointF at=soupSpot(position,!below,phase);
        if(item.kind>=0 && !below){
            const auto top=surfaceHeap.point(position,.52f+.48f*item.fill);
            at={soupCenterX+top.X*piece,109.f-std::min(6.f,volume)+top.Y*piece};
        }
        placed[n++]={at,i};
    }
    std::stable_sort(placed.begin(),placed.begin()+n,[&](const Item& a,const Item& b){
        return a.point.Y<b.point.Y;
    });
    for(int i=0;i<n;++i)
        dishPiece(g,items[placed[i].at],placed[i].point,p,staples,piece);
}

inline void servedDish(Graphics& g,const PortionBag* amounts,const ToppingPile* live=nullptr,const Staples& staples=Staples{},
                       int albumToppings=11,bool soup=false,float blend=90.f,
                       const PortionBag* recipeAmounts=nullptr,const Game::WrapSizes& sizes={},float sceneScale=1.f,
                       const WrapperServingMotion& motion={}){
    const int base=taste::potBase(staples);
    const bool skin=taste::isWrapper(base);
    if(soup){
        ScopedGraphicsState bowl(g);
        g.TranslateTransform(0,-34);
        g.ScaleTransform(soupScale,soupScale);
        g.TranslateTransform(-soupCenterX,-soupCenterY);
        const auto& back=sceneProp("core:prop/soup-container-back");
        const auto& rim=sceneProp("core:prop/soup-container-inner-rim");
        const auto& broth=sceneProp("core:prop/soup-container-soup");
        const auto& front=sceneProp("core:prop/soup-container-front");
        if(back.svg)svg_asset::render(g,*back.svg);
        if(rim.svg)svg_asset::render(g,*rim.svg);
        if(broth.svg)svg_asset::render(g,*broth.svg);
        if(!amounts){
            ui_font::TextFont font(msg::unknownDishIcon.wide(),60,true);
            SolidBrush brush(rgb(0x777C70));g.DrawString(msg::unknownDishIcon.wide(),1,&font.font,PointF(150,60),&brush);
        }else{
            const char* id=skin?platedSkin(base,true,eggPortions(recipeAmounts?*recipeAmounts:*amounts)):nullptr;
            const int held=std::min(Game::wrapperCount,soupWrapperSlots);
            const float phase=portionPhase(*amounts,staples);
            auto bowlPieces=[&](int from,int to,float y,float narrow,float halfWidth){
                ScopedGraphicsState pieces(g);
                g.TranslateTransform(soupCenterX,y);
                g.ScaleTransform(1.f/soupScale,1.f/soupScale);
                platedPieces(g,base,id,*amounts,blend,sizes,from,to,narrow,halfWidth*soupScale,phase,sceneScale,.58f,false,motion,from==0);
            };
            // What the broth still holds sits below its own surface and is washed by the
            // soup again, so the main ingredients read as being in the soup rather than on it.
            {
                ScopedGraphicsState sunk(g);
                GraphicsPath body;soupBody(body);
                g.SetClip(&body,CombineModeIntersect);
                soupFood(g,*amounts,live,staples,albumToppings,!skin,true,1.f/soupScale);
                if(skin)bowlPieces(0,held,252.f,.7f,125.f);
            }
            if(broth.svg)svg_asset::render(g,*broth.svg,88);
            // Surface wrappers stay in front of the topping pile so every piece keeps its edge.
            {
                ScopedGraphicsState afloat(g);
                GraphicsPath wall;soupFrontWall(wall);
                g.SetClip(&wall,CombineModeIntersect);
                soupFood(g,*amounts,live,staples,albumToppings,!skin,false,1.f/soupScale);
                if(skin)bowlPieces(held,Game::wrapperCount,102.f,1.f,151.f);
            }
        }
        if(front.svg)svg_asset::render(g,*front.svg);
        return;
    }
    auto box=plugins::content().prop(plugins::Prop::box).svg.get();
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
        // The box's own outline hides what the food no longer fits across, while the pile may
        // still heap above the back rim. `body` is only the front wall, so the clip is the
        // opening outline plus the air above its back edge, and that air is as wide as the
        // opening itself so nothing is cut off at the sides.
        ScopedGraphicsState contents(g);
        GraphicsPath mouth;
        append(mouth,layers[2]);
        mouth.SetFillMode(FillModeWinding);
        // The air above the back rim is as wide as the whole box, so a pile that spreads past
        // the opening is never cut off at the sides.
        mouth.AddRectangle(RectF(-66,-400,132,385));
        g.SetClip(&mouth,CombineModeIntersect);
        // The box is 132 units wide, so no piece is left hanging past its sides.
        boxedFood(g,*amounts,live,staples,albumToppings,false,1.f,blend,66.f,recipeAmounts,sizes,sceneScale,motion);
    }
    // The low front pieces sit behind the foam rim and its thick front wall.
    ScopedGraphicsState front(g);
    g.SetClip(RectF(-66,12,132,25),CombineModeIntersect);
    wall();
    svg_asset::fillPath(g,lip,layers[2]);
    Pen rim(rgb(layers[2].stroke),layers[2].width);g.DrawPath(&rim,&lip);
    svg_asset::render(g,{box->name,layers+5,1});
}

inline void servingCounts(Graphics& g,const PortionBag& p){
    SolidBrush inkText(rgb(0xFFF7E8));
    int row=0;
    for(int k=0;k<ingredientCount();++k){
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
    const svg_asset::Asset& skin;
    explicit Bowl(const Motion& m,const plugins::Entry& appearance):rimHeight(m.rimHeight()),
        bottomX(190.f),bottomY(256.f),skin(appearance.art.svg?*appearance.art.svg:*plugins::content().baseWok.svg) {}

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

    // The mouth plus the air above its back rim. Food may heap over the back rim, but it can
    // never show past the rim's sides or below its front lip, so no piece crosses the pot's
    // outline or its base however far the piece's own art reaches.
    void mouth(GraphicsPath& path) const {
        rimSegment(path,0);
        path.SetFillMode(FillModeWinding);
        path.AddRectangle(RectF(190.f-81.f,-400.f,162.f,400.f+218.f));
    }
};

inline void projectWokPath(GraphicsPath& path,const Bowl& bowl,const svg_asset::Layer& layer,bool fixedLower=false){
    svg_asset::appendPath(path,layer,[&](float x,float y,std::size_t command,std::size_t){
        return PointF(x,fixedLower && command>2?y:218.f+bowl.rimHeight*((y-218.f)/32.f));
    });
}

// The SVG pot scales only the front half of its mouth ring with the mouth the food is clipped to
// and leaves the wall exactly as drawn, so the mouth follows the pitch while the body keeps the
// depth it was authored with. The rim has to follow the mouth exactly: when it did not, food at
// the front lip showed past the pot on one pitch and stopped short of it on the other.
// Split the mesh the same way. The lip curve carries the front ring, which scales; everything
// outside it is wall, which stays. The two meet at the side rim points, where scaling changes
// nothing, so no blend band is needed. The old 26-unit band hid the join but also dragged the
// upper wall down as the pot tilted, which straightened the sides and widened the bottom into a
// basin.
inline float projectWokY(float x,float y,float rimHeight){
    constexpr float rim=218.f,lipDrop=40.f,axis=190.f,radius=81.f;
    const float k=rimHeight/lipDrop;
    const float dx=std::clamp((x-axis)/radius,-1.f,1.f);
    const float lip=rim+lipDrop*std::sqrt(std::max(0.f,1.f-dx*dx));
    // The ring's own points sit exactly on the lip, so the comparison needs a little slack or a
    // rounding difference swaps a ring point for a wall point and opens a gap at the front.
    return y<=lip+0.5f?rim+(y-rim)*k:y;
}

// A mesh pot is one mesh drawn in two slices that surround the food, so the caller builds it
// once per frame and hands the same paths to both slices.
inline MeshDrawing wokMeshDrawing(const plugins::Entry& e,float rimHeight,const catmesh::Motion& motion){
    std::vector<int> parts(e.mesh->parts.size());
    for(size_t i=0;i<parts.size();++i)parts[i]=int(i);
    return MeshDrawing(*e.mesh,catmesh::V{},motion,false,catmesh::Pose{},std::vector<int>{},catmesh::V{},
        CatExpression{},parts,
        [rimHeight](int,catmesh::V,catmesh::V posed){
            return PointF(float(posed.x),projectWokY(float(posed.x),float(posed.y),rimHeight));
        },true);
}

inline void meshWok(Graphics& g,const Bowl& bowl,const plugins::Entry& e,bool front,const catmesh::Motion& motion){
    const int begin=front?e.frontStart:0,end=front?INT_MAX:e.frontStart;
    wokMeshDrawing(e,bowl.rimHeight,motion).draw(g,catmesh::Pass::front,begin,end);
}
inline void wokInterior(Graphics& g,const Bowl& bowl,const plugins::Entry& appearance,const catmesh::Motion& motion={}){
    if(appearance.mesh){meshWok(g,bowl,appearance,false,motion);return;}
    const bool cream=appearance.tier==1,aged=appearance.art.svg->count>=7;
    const auto& skin=bowl.skin;
    const auto* handle=plugins::content().prop(plugins::Prop::handle).svg.get();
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

inline void wokFront(Graphics& g,const Bowl& bowl,const plugins::Entry& appearance,const catmesh::Motion& motion={}){
    if(appearance.mesh){meshWok(g,bowl,appearance,true,motion);return;}
    const bool cream=appearance.tier==1;
    const auto& skin=bowl.skin;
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

inline void riceLayer(Graphics& g,const Motion& m,const Game& game,FoodLayer layer,const NoodleVisuals* noodles){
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
    // The main ingredient that has just dropped into the empty wok squashes and springs back
    // as it settles. Only the staple moves: the toppings that land on it are not a shape
    // change of the main ingredient.
    const ServingPop landed=servingPop(float(m.now-m.stapleAt));
    const bool landing=landed.x!=1.f||landed.y!=1.f;
    const float wrapperFry=wrapperFryProgress(game);
    auto drawGrainPiece=[&](int i,PointF p,const kitchen::Grain& grain,float opacity){
        const auto part=staplePart(game.potStaples,i);
        const auto& entry=staple(part.kind);
        if(taste::isWrapper(part.kind)&&entry.art.svg){
            const bool flying=grain.phase==kitchen::GrainPhase::airborne||grain.phase==kitchen::GrainPhase::spilling;
            const auto view=flying?grain.flightView:m.currentView();
            float depth=view.depth;
            if(flying){
                const float launch=Motion::tossLaunchSpeed(grain);
                const float flight=std::clamp(.5f-.5f*grain.vz/launch,0.f,1.f);
                const float face=std::cos(flight*6.2831853f);
                depth*=std::copysign(std::max(.10f,std::abs(face)),face);
            }
            const WrapperPlane project(grain.angle,depth,view.angle);
            const auto& unit=entry.art;
            const float size=wrapperArtScale(unit,wrapperSkinWidth(entry),kitchenSceneScale);
            ScopedGraphicsState piece(g);
            g.TranslateTransform(p.X,p.Y);
            g.ScaleTransform(size,size);
            const float cx=unit.box[0]+unit.box[2]/2,cy=unit.box[1]+unit.box[3]/2;
            renderWrapper(g,unit,m.visible,float(game.blend),i,wrapperFry,true,BYTE(255*opacity),
                          [&](float x,float y){return project(x-cx,y-cy);});
            return;
        }
        if(!entry.grain||!entry.art.svg){
            const auto flex=noodles?noodles->local(i,grain.angle):NoodleFlex{};
            stapleMorsel(g,part.kind,p.X,p.Y,staplePieceScale(entry),grain.angle*57.3f,m.visible,game.blend,BYTE(255*opacity),i,flex,game.mainCooked(part));return;
        }
        auto sprite=entry.art.svg.get();
        const float dx=std::cos(grain.angle)*(1.7f+grain.variation),dy=std::sin(grain.angle)*1.65f;
        const float stain=lightStain(m.visible)>0?std::max(blend*.88f,(1-blend)*std::max(0.f,1-(grain.home-kitchen::Vec{5,0}).length()/18.f)):0;
        svg_asset::renderPaint(g,*sprite,BYTE(255*opacity),[&](std::size_t layer,unsigned color){
            if(layer==0)return color;
            return foodTint(riceTint(color,i%3?0xD7AB78:0xEDD0A1,stain),m.visible,game.blend);
        },[&](float x,float y){return PointF(p.X+x*.5f*dx,p.Y+x*.5f*dy+y);},i%3==0);
    };
    auto drawGrain=[&](int i,PointF p,FoodLayer phase,float opacity){
        const auto& grain=m.grains[i];
        if(opacity<=0 || projectedLayer(p,phase)!=layer)return;
        const auto part=staplePart(game.potStaples,i);
        if(!stapleVisible(part))return;
        // A skin that already ate its share is drawn as a dumpling instead.
        if(taste::isWrapper(part.kind) && part.ordinal<Game::wrapperCount && part.ordinal<game.wrapped)return;
        if(landing){
            ScopedGraphicsState pop(g);
            g.TranslateTransform(p.X,p.Y);g.ScaleTransform(landed.x,landed.y);g.TranslateTransform(-p.X,-p.Y);
            drawGrainPiece(i,p,grain,opacity);
            return;
        }
        drawGrainPiece(i,p,grain,opacity);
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
    for(int sauce=0;sauce<ingredientCount();++sauce)if(isWet(sauce) && m.visible[sauce]){
        const float fresh=std::clamp(float(1-(m.now-m.landedAt[sauce])/1.3),0.f,1.f);
        float wet=std::max(1-blend,fresh*.8f);
        if(ingredient(sauce).wet==plugins::Wet::paste)wet=std::max(wet,.14f);
        if(ingredient(sauce).subtle)wet*=.65f;
        std::array<PointF,7> beads{};std::array<float,7> opacity{};PointF center{};
        for(int j=0;j<7;++j){
            const auto& carrier=m.grains[5+j*3];beads[j]=grainPoint(m,carrier);
            if(projectedLayer(beads[j],foodLayer(carrier))==layer)opacity[j]=carrier.opacity;
            center.X+=beads[j].X/7;center.Y+=beads[j].Y/7;
        }
        if(wet<=.04f)continue;
        const float volume=std::min(3.f,1.f+.30f*std::log(float(m.visible[sauce])));
        const float size=kitchenPieceScale(sauce)*wet*volume;
        unsigned color=ingredient(sauce).lightTint?0x805236:ingredient(sauce).color;
        float melt=0;
        if(ingredient(sauce).wet==plugins::Wet::lard){
            melt=std::clamp(std::max(blend,float(m.now-m.landedAt[sauce])/2.8f),0.f,1.f);
            color=riceTint(0xFFFBE9,0xE8CD83,melt);
        }
        for(int j=0;j<7;++j){
            const auto& carrier=m.grains[5+j*3];
            const float spread=.24f+.76f*std::clamp((carrier.z-m.surface(carrier.pos)-carrier.layer)/35.f,0.f,1.f);
            beads[j].X=center.X+5+(beads[j].X-center.X)*spread+(ingredient(sauce).lightTint?0:float(sauce%3-1)*4);
            beads[j].Y=center.Y+(beads[j].Y-center.Y)*spread;
        }
        const float transparency=ingredient(sauce).wet==plugins::Wet::lard?1-.70f*melt:1;
        for(int a=0;a<7;++a)for(int b=0;b<a;++b){
            const float distance=std::hypot(beads[a].X-beads[b].X,beads[a].Y-beads[b].Y);
            const float alpha=std::min(opacity[a],opacity[b])*transparency;
            if(distance<9*size && alpha>0)line(g,color,5.5f*size-distance*.38f,beads[a].X,beads[a].Y,beads[b].X,beads[b].Y,BYTE(255*alpha));
        }
        for(int j=0;j<7;++j)if(opacity[j]>0){
            const auto at=beads[j];
            if(ingredient(sauce).wet==plugins::Wet::paste||ingredient(sauce).wet==plugins::Wet::oil)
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

// Food that sits in the wok is clipped to the wok's mouth, so a piece whose art reaches past
// the rim or below the front lip never shows outside the pot. Airborne food keeps no clip.
inline void rice(Graphics& g,const Motion& m,const Game& game,FoodLayer layer,const NoodleVisuals* noodles=nullptr,const GraphicsPath* mouth=nullptr){
    if(!mouth){riceLayer(g,m,game,layer,noodles);return;}
    ScopedGraphicsState clipped(g);
    g.SetClip(mouth,CombineModeIntersect);
    riceLayer(g,m,game,layer,noodles);
}

// The dumplings a wrapper pot has folded so far, drawn over the remaining skins.
inline void wrappedDumplings(Graphics& g,const Motion& m,const Game& game,const GraphicsPath* mouth=nullptr){
    if(!game.wrapperPot() || game.wrapped<=0)return;
    const int base=taste::potBase(game.potStaples);
    const char* family=taste::isWontonSkin(base)?"core:prop/wonton-":"core:prop/boiled-dumpling-";
    const int stride=std::max(1,staple(base).stride);
    const float fry=eggPortions(game.portions)>=10?0.f:wrapperFryProgress(game);
    ScopedGraphicsState clipped(g);
    if(mouth)g.SetClip(mouth,CombineModeIntersect);
    for(int i=0;i<game.wrapped && i<Game::wrapperCount;++i){
        const auto& unit=sceneProp((std::string(family)+std::to_string(i%5+1)).c_str());
        if(!unit.svg)continue;
        const auto at=grainPoint(m,m.grains[(i*stride)%kitchen::grainCount]);
        const float width=dumplingWidth*wrapperScale(game.wrapSize[i]);
        const float size=wrapperArtScale(unit,width,kitchenSceneScale);
        // A skin that has just eaten its share swells into this shape, so it springs the
        // way the served box does. Only the skin that changed is affected.
        const auto pop=servingPop(float(m.now-m.foldedAt[i]));
        ScopedGraphicsState state(g);
        g.TranslateTransform(at.X,at.Y-4);
        g.ScaleTransform(size*pop.x,size*pop.y);
        g.TranslateTransform(-unit.box[0]-unit.box[2]/2,-unit.box[1]-unit.box[3]/2);
        renderWrapper(g,unit,m.visible,float(game.blend),i,fry);
    }
}

inline void spatula(Graphics& g,const plugins::Entry& item,const catmesh::Motion& motion={}){
    ScopedGraphicsState state(g);g.ScaleTransform(item.scaleX,1.f);g.TranslateTransform(-item.grip.x,-item.grip.y);
    if(item.mesh)MeshDrawing(*item.mesh,{},motion).draw(g);
    else image(g,item.art,255,84);
}
}
