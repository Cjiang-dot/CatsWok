#pragma once
#include "core/messages.h"
#include "art.h"
#include <vector>
#include <algorithm>
#include <cmath>
#include <memory>
#include <cwctype>
namespace backkitchen {
using namespace drawing;
inline void text(Graphics& g,const std::wstring& s,float x,float y,float width,float size=14,unsigned color=0x51443A,bool bold=false,float height=28){
    ui_font::TextFont font(s,size,bold);
    SolidBrush brush(art::rgb(color));StringFormat format;format.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(s.c_str(),-1,&font.font,RectF(x,y,width,height),&format,&brush);
}
inline bool inside(RectF r,float x,float y){return x>=r.X && y>=r.Y && x<r.X+r.Width && y<r.Y+r.Height;}
inline bool onToolsTitle(float x,float y){return inside({22,15,112,36},x,y);}
inline void button(Graphics& g,RectF r,const std::wstring& label,bool on=false,bool enabled=true){
    art::roundBox(g,on?0x766043:0xE9DFC9,r.X,r.Y,r.Width,r.Height,7);
    text(g,label,r.X+10,r.Y+7,r.Width-16,13,enabled?(on?0xFFF8E7:0x5C4B3A):0xA99F8C,on,25);
}
enum class Kind {staple,item,base,pot};
struct Entry {Kind kind;int id;};
struct UI {
    int scroll=0,wardrobe=0,foodGroup=-1,focus=0;
    int packIndex=0,detailPage=0;
    bool reloadRequested=false,folderRequested=false;
    std::vector<plugins::Preference> pending;
    bool capturingKey=false;
    int settingsPage=0;
    std::wstring note,foodSearch;
    bool trayBatch=false;
    std::set<plugins::ContentId> traySelection;
    std::set<int> selectedTrays;
    int dragTray=-1,heldTray=-1;
    double heldSince=0;
    PointF pointerStart,sweepPoint;
    bool sweepingTrays=false;
    art::TrayMoves dragMoves;
    kitchen::Vec dragResidual{};
    std::map<int,art::TraySettle> traySettles;
    double traySettleTime=0;
    std::uint32_t trayDragStep=0,traySettleFrame=0;
    bool dragValid=false,holdConsumed=false;
    static constexpr i18n::Message tabs[]={msg::bases,msg::seasonings,msg::ingredients,msg::wardrobe,msg::recipes,msg::settings};
    static plugins::Kind shelfFor(int group){return plugins::Kind(std::clamp(group,0,3));}
    static plugins::Handle handle(const Game& game,Entry e){
        if(e.kind==Kind::base)return game.registry->defaults.at(e.id);
        if(e.kind==Kind::pot)return game.saucepanHandle();
        return game.kitchenTab==3?plugins::Handle(e.id):game.foodHandle(e.id);
    }
    static const plugins::Image& propArt(const Game& game,const char* id){
        static const plugins::Image none;
        const auto h=game.registry->find(id);
        return h==plugins::invalid?none:(*game.registry)[h].art;
    }
    float top(const Game& game) const{return game.kitchenTab>=4?122.f:(game.kitchenTab==0?198.f:(game.kitchenTab==2?226.f:182.f));}
    static RectF searchBox(int width){return {110,178,std::max(40.f,width-210.f),32};}
    static RectF clearSearchBox(int width){return {width-84.f,178,62,32};}
    static std::wstring foldSearch(std::wstring text) {
        for(auto& c:text)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
        return text;
    }
    std::wstring searchTerm() const {
        auto space=[](wchar_t c){return std::iswspace(c) || c==0x3000;};
        size_t first=0,last=foodSearch.size();while(first<last && space(foodSearch[first]))++first;while(last>first && space(foodSearch[last-1]))--last;
        return foldSearch(foodSearch.substr(first,last-first));
    }
    bool search(std::wstring value){if(foodSearch==value)return false;foodSearch=std::move(value);scroll=focus=0;note.clear();return true;}
    float rowHeight(const Game& game) const{return game.kitchenTab==4?144.f:126.f;}
    std::vector<Entry> entries(const Game& game) const {
        std::vector<Entry> out;
        if(game.kitchenTab==0){
            if(game.saucepanHandle()!=plugins::invalid)out.push_back({Kind::pot,0});
            for(int i=0;i<stapleCount();++i)out.push_back({Kind::staple,i});
        }
        else if(game.kitchenTab==1 || game.kitchenTab==2){
            const auto query=searchTerm();
            for(int i=0;i<ingredientCount();++i)
                if(isSeasoning(i)==(game.kitchenTab==1) && (game.kitchenTab==1 || foodGroup<0 || ingredientGroup(i)==foodGroup) &&
                   (game.kitchenTab!=2 || query.empty() || foldSearch(ingredient(i).name).find(query)!=std::wstring::npos))
                    out.push_back({Kind::item,i});
        }else if(game.kitchenTab==3){
            if(shelfFor(wardrobe)==plugins::Kind::hat)out.push_back({Kind::base,wardrobe});
            for(auto h:game.registry->of(shelfFor(wardrobe))){
                const auto& entry=(*game.registry)[h];
                // The santa hat is intentionally svg-pair so its droop can swing without a
                // mesh; the usual mesh-only wardrobe filter would hide it entirely.
                if(entry.mesh || (entry.kind==plugins::Kind::hat && entry.style==plugins::Style::santa))
                    out.push_back({Kind::item,int(h)});
            }
        }
        return out;
    }
    // The cookbook page scrolls: the stir-fry stall alone shows fifteen slots.
    static int stallRows(int stall){return (taste::stallSlots[stall]+4)/5;}
    static float stallContentHeight(int stall){return 300.f+stallRows(stall)*144.f+12.f;}
    static RectF stallSlotBox(int slot,int width){
        const float cell=(width-48.f)/5-7;
        return {24+(slot%5)*(cell+7),300+(slot/5)*144.f,cell,137};
    }
    static RectF stallSlotPreference(int slot,int width){
        const auto box=stallSlotBox(slot,width);
        return {box.X+8,box.Y+box.Height-30,box.Width-16,24};
    }
    int maximum(const Game& game,int height) const {
        if(game.kitchenTab==5)return 0;
        if(game.kitchenTab==4)return std::max(0,int(stallContentHeight(game.stallPage)-(height-48.f)));
        const int rows=(int(entries(game).size())+1)/2;
        return std::max(0,int(rows*rowHeight(game)-(height-48-top(game))));
    }
    void constrain(const Game& game,int height){scroll=std::clamp(scroll,0,maximum(game,height));}
    void moveScroll(const Game& game,int amount,int height){suppressTrayPress();scroll+=amount;constrain(game,height);}
    void setTab(Game& game,int tab){
        game.kitchenTab=std::clamp(tab,0,5);
        if(tab!=1 && tab!=2){trayBatch=false;traySelection.clear();}
        if(tab!=5 && settingsPage==3){settingsPage=0;selectedTrays.clear();}
        cancelPointer();game.dirty=true;scroll=0;focus=0;capturingKey=false;note.clear();
    }
    RectF card(const Game& game,int index,int width) const{
        const float w=(width-52.f)/2;
        return {20+(index%2)*(w+12),top(game)+(index/2)*rowHeight(game)-scroll,w,rowHeight(game)-12};
    }
    static std::wstring capacityText(const Game& game) {
        return game.capacity()==INT_MAX ? msg::unlimitedCapacity.wide() : msg::capacityPortions.format(game.capacity());
    }
    static bool baseOn(const Game& game,int group){
        return game.inventory.slot(shelfFor(group))==game.registry->defaults[group];
    }
    void flipStall(Game& game,int delta){game.stallPage=(game.stallPage+delta+taste::stallCount)%taste::stallCount;game.dirty=true;scroll=0;focus=-1;note.clear();}
    bool guideStall(Game& game,int s){
        if(game.ownsStallIngredient(s)){game.placeStallSeasonings(s);note=msg::regionSeasoningsPlaced.wide();return true;}
        setTab(game,1);auto list=entries(game);
        for(int n=0;n<int(list.size());++n)if(taste::seasoningStall(ingredient(list[n].id).seasonGroup)==s){focus=n;scroll=int((n/2)*rowHeight(game));break;}
        note=msg::regionSeasoningPurchaseHint.wide();return true;
    }
    static float regionFit(int height){return std::min(1.f,std::max(.45f,(height-122.f)/(650-122.f)));}
    static PointF settingsPoint(float x,float y,int width,int height){const float fit=regionFit(height);return {(x-width*(1-fit)/2)/fit,(y-122*(1-fit))/fit};}
    static RectF gestureChoice(int index,int width){const float w=(width-94.f)/2;return {40+index*(w+14),505,w,36};}
    static RectF soupChanceChoice(int index,int width){const float w=(width-80.f)/4;return {40+index*w,612,w-10,30};}
    static RectF alternateSoupToggle(int width){return {width-300.f,550,260,30};}
    bool trayEditor(const Game& game) const{return game.kitchenTab==5 && settingsPage==3;}
    bool trayMode(const Game& game) const{return trayBatch || trayEditor(game);}
    void cancelPointer(){heldTray=dragTray=-1;holdConsumed=dragValid=sweepingTrays=false;dragMoves.clear();dragResidual={};}
    void suppressTrayPress(){if(heldTray>=0 || dragTray>=0 || sweepingTrays){cancelPointer();holdConsumed=true;}}
    void openTrayEditor(Game& game){setTab(game,5);settingsPage=3;selectedTrays.clear();}
    bool exitTrayMode(const Game& game){
        if(!trayMode(game))return false;
        if(trayEditor(game))settingsPage=0;
        trayBatch=false;traySelection.clear();selectedTrays.clear();cancelPointer();note.clear();return true;
    }
    static RectF trayEditorTab(){return {319,130,150,30};}
    static RectF trayTools(int index,int width){const float w=(width-72.f)/5;return {36+index*w,606,w-7,32};}
    static RectF trayBatchButton(int index,int width,int height){return {width-340.f+index*108.f,height-39.f,102,32};}
    struct TrayBoard {
        RectF rect;
        float x,y,scale;
        kitchen::Vec point(PointF p) const{return {(p.X-x)/scale,(p.Y-y)/scale};}
    };
    // The canvas also frames the ghost cat and pots drawn under the trays, so the view keeps
    // them whole. That brings the scale close to 1:1, which makes the trays the same size here
    // as they are in the kitchen.
    static TrayBoard trayBoard(const art::TrayLayout& layout,int width,const Game& game){
        const RectF rect{30,209,width-60.f,356};
        float left=-125,right=625,top=52,bottom=294;
        for(int id:layout.order)for(const auto& face:art::trayFaces(layout.positions[id]))for(auto p:face){
            left=std::min(left,p.x-14);right=std::max(right,p.x+14);
            top=std::min(top,p.y-12);bottom=std::max(bottom,p.y+12);
        }
        left=std::min(left,-150.f);right=std::max(right,620.f);
        top=std::min(top,8.f);bottom=std::max(bottom,302.f);
        if(game.ownsSaucepan())bottom=std::max(bottom,368.f);
        const float scale=std::min(rect.Width/(right-left),rect.Height/(bottom-top));
        return {rect,rect.X+(rect.Width-(right+left)*scale)/2,rect.Y+(rect.Height-(bottom+top)*scale)/2,scale};
    }
    // Flat silhouette of what the trays will cover in the kitchen. It only positions things:
    // nothing here is hit-tested, stored, or allowed to block a placement. The cat and the wok
    // in front of it go into one path and one fill, so their overlap keeps a single tint
    // instead of doubling up into a darker patch.
    static void addGhostRing(GraphicsPath& path,std::vector<PointF>& points){
        if(points.size()<3)return;
        // Rings come out of the artwork in whatever direction each part was drawn: the body runs
        // clockwise and the head counter-clockwise, so one winding fill cancels them where they
        // overlap and punches the neck out. Force a single direction so the shape stays solid.
        float twiceArea=0;
        for(size_t k=0;k<points.size();++k){
            const PointF& a=points[k];
            const PointF& b=points[(k+1)%points.size()];
            twiceArea+=a.X*b.Y-b.X*a.Y;
        }
        if(twiceArea>0)std::reverse(points.begin(),points.end());
        // AddPolygon starts its own figure, so one part cannot trail a line back to the last
        // point of the part before it.
        path.AddPolygon(points.data(),INT(points.size()));
    }
    static void ghostCat(GraphicsPath& path,const Game& game){
        const auto& body=(*game.registry)[game.inventory.slot(plugins::Kind::character)];
        if(body.mesh){
            const auto frame=catmesh::evaluate(*body.mesh,{0,0},catmesh::Motion{},false);
            for(size_t i=0;i<frame.shapes.size() && i<body.mesh->parts.size();++i){
                const auto& shape=frame.shapes[i];
                // Fill parts only: the clip and mask shapes are whole-canvas rectangles and
                // would flood the page grey.
                if(!shape.visible || body.mesh->parts[i].role!=3)continue;
                for(const auto& line:shape.lines){
                    std::vector<PointF> points;
                    points.reserve(line.size());
                    for(const auto& v:line)points.push_back(PointF(float(v.x),float(v.y)));
                    addGhostRing(path,points);
                }
            }
        }else{
            const character::Skin& skin=body.rig?*body.rig:character::active();
            kitchen::Motion neutral;
            art::HeadSurface head(neutral,skin);
            head.outline(path);
            art::seatedBody(path,neutral.cat,skin);
        }
    }
    static void ghostWok(GraphicsPath& path){
        const auto pose=kitchen::Motion{}.wokPose();
        // The wok's own footprint rather than Bowl::mouth: that path adds a tall rectangle for
        // clipping food and would shadow the whole page. Drawn low and wide so its weight sits at
        // the cat's paws the way the wok does in the kitchen; the rim is a flat superellipse
        // instead of a circle so the shoulders stay soft where the shape leaves the cat.
        constexpr float drop=41.f,rx=104.f,rimRise=16.f,bowlDrop=46.f,segment=6.2831853f/64.f;
        const float cs=std::cos(pose.angle),sn=std::sin(pose.angle);
        std::vector<PointF> ring;
        ring.reserve(64);
        for(int i=0;i<64;++i){
            const float t=segment*float(i),c=std::cos(t),s=std::sin(t);
            const float run=std::max(0.f,1.f-std::pow(std::fabs(c),6.f));
            const float x=c*rx,y=s<0?-rimRise*std::pow(run,.1666667f):bowlDrop*s;
            ring.push_back(PointF(pose.center.x+x*cs-y*sn,pose.center.y+drop+x*sn+y*cs));
        }
        addGhostRing(path,ring);
    }
    // The cat and the wok go down as one opaque mask and come back as one flat tint: a single
    // fill keeps their overlap even instead of stacking two alphas into a darker patch, and the
    // thin seam stroke closes the hairline gaps where separate parts only just touch. The mask is
    // cached because this page repaints with the window.
    static void ghostInk(Graphics& page,const Game& game,const TrayBoard& board){
        const int w=std::max(1,int(std::ceil(board.rect.Width)));
        const int h=std::max(1,int(std::ceil(board.rect.Height)));
        struct Cache{
            std::unique_ptr<Bitmap> image;
            const void* character=nullptr;
            int width=0,height=0;
        };
        // Deliberately leaked: a static Bitmap would be destroyed after GDI+ shuts down.
        static Cache& cache=*new Cache;
        const auto& body=(*game.registry)[game.inventory.slot(plugins::Kind::character)];
        const void* character=body.mesh?(const void*)&*body.mesh:(const void*)&*body.rig;
        if(!cache.image || cache.character!=character || cache.width!=w || cache.height!=h){
            cache.image.reset(new Bitmap(w,h,PixelFormat32bppPARGB));
            cache.character=character;cache.width=w;cache.height=h;
            Graphics mask(cache.image.get());
            mask.Clear(Color(0,0,0,0));
            mask.SetSmoothingMode(SmoothingModeAntiAlias);
            mask.TranslateTransform(board.x-board.rect.X,board.y-board.rect.Y);
            mask.ScaleTransform(board.scale,board.scale);
            GraphicsPath ghost;
            ghostCat(ghost,game);
            ghostWok(ghost);
            ghost.SetFillMode(FillModeWinding);
            SolidBrush opaque(Color(255,0,0,0));
            mask.FillPath(&opaque,&ghost);
            Pen seam(Color(255,0,0,0),3.2f);
            seam.SetLineJoin(LineJoinRound);
            mask.DrawPath(&seam,&ghost);
        }
        ColorMatrix tint{};
        tint.m[0][0]=tint.m[1][1]=tint.m[2][2]=1.f;
        tint.m[3][3]=44.f/255.f;
        ImageAttributes attributes;
        attributes.SetColorMatrix(&tint);
        art::ScopedGraphicsState state(page);
        page.DrawImage(cache.image.get(),RectF(board.rect.X,board.rect.Y,float(w),float(h)),
                       0.f,0.f,float(w),float(h),UnitPixel,&attributes);
    }
    static void ghostSaucepan(Graphics& g){
        const float w=art::saucepanWidth,h=art::saucepanHeight;
        SolidBrush brush(Color(32,0x3A,0x34,0x2C));
        g.FillEllipse(&brush,art::saucepanSpot.x-w/2,art::saucepanSpot.y-h/2,w,h);
    }
    enum class TrayLayer { all, still, live };
    bool trayIsDragged(int id) const {return dragTray>=0 && selectedTrays.count(id)!=0;}
    // The cached page owns the still trays. A tray that is being dragged or settling is painted
    // on the overlay instead, so pointer motion and settle frames never rebuild the whole page.
    void paintTrayBoard(Graphics& g,const Game& game,int width,TrayLayer layer) const{
        const bool overlayOnly=layer==TrayLayer::live;
        art::TrayLayout layout(game);
        const auto board=trayBoard(layout,width,game);
        art::ScopedGraphicsState canvas(g);
        g.SetClip(board.rect,CombineModeIntersect);
        if(!overlayOnly)ghostInk(g,game,board);
        g.TranslateTransform(board.x,board.y);g.ScaleTransform(board.scale,board.scale);
        if(!overlayOnly && game.ownsSaucepan())ghostSaucepan(g);
        // Draw the drag at its target even when the drop is blocked. Snapping a rejected
        // tray back to its old cell made the box jump under the cursor mid-drag; the red
        // outline now carries the warning while the box keeps following the pointer.
        if(layer!=TrayLayer::still && !dragMoves.empty()){
            for(const auto& [id,p]:dragMoves)layout.positions[id]=p;
            layout.sort();
        }
        for(int id:layout.order){
            const auto settle=traySettles.find(id);
            const bool dragging=trayIsDragged(id);
            const bool live=dragging || settle!=traySettles.end();
            if(layer!=TrayLayer::all && live!=overlayOnly)continue;
            art::brickTray(g,layout.positions[id],id,false,game.biasChance,true,0,
                           selectedTrays.count(id)!=0,dragging && !dragValid &&
                               (!dragMoves.empty() || dragResidual.x!=0 || dragResidual.y!=0),0,
                           settle!=traySettles.end()?&settle->second:nullptr,traySettleTime,
                           dragging?dragResidual:kitchen::Vec{});
        }
    }
    void paintTrayEditor(Graphics& g,const Game& game,int width,bool omitLiveTrays){
        art::TrayLayout layout(game);
        const auto board=trayBoard(layout,width,game);
        text(g,msg::trayLayoutHelp.wide(),32,178,width-64.f,12,0x67563F,false,24);
        art::roundBox(g,0xEDE4CF,board.rect.X,board.rect.Y,board.rect.Width,board.rect.Height,12);
        paintTrayBoard(g,game,width,omitLiveTrays?TrayLayer::still:TrayLayer::all);
        const bool selected=!selectedTrays.empty();
        std::wstring info=note;
        if(info.empty() && selected)
            info=selectedTrays.size()==1?ingredient(*selectedTrays.begin()).name:msg::trayBatchCount.format(selectedTrays.size());
        text(g,info,38,575,width-76.f,13,0x67563F,true,25);
        const auto layerAllowed=[&](int change){return selected && std::all_of(selectedTrays.begin(),selectedTrays.end(),[&](int id){
            const int layer=layout.positions[id].layer+change;
            return layer>=0 && layer<=TrayPosition::topLayer;
        });};
        button(g,trayTools(0,width),msg::lowerTray.wide(),false,layerAllowed(-1));
        button(g,trayTools(1,width),msg::raiseTray.wide(),false,layerAllowed(1));
        button(g,trayTools(2,width),msg::flipTray.wide(),false,selected);
        button(g,trayTools(3,width),msg::restoreTrayLayout.wide(),false,!game.inventory.trayPositions.empty());
        if(layout.pages>1)button(g,trayTools(4,width),msg::trayPage.format(layout.page+1,layout.pages));
    }
    // Device-independent bounds of the live tray layer, after the same fit transform that
    // paintSettings applies. The window uses this to repaint only the moving boxes.
    RectF trayOverlayBounds(const Game& game,int width,int height) const{
        const auto board=trayBoard(art::TrayLayout(game),width,game);
        const float fit=regionFit(height);
        return {board.rect.X*fit+width*(1-fit)/2,board.rect.Y*fit+122*(1-fit),
                board.rect.Width*fit,board.rect.Height*fit};
    }
    void paintTrayOverlay(Graphics& g,const Game& game,int width,int height) const{
        if(!trayEditor(game) || (dragTray<0 && traySettles.empty()))return;
        const float fit=regionFit(height);
        art::ScopedGraphicsState state(g);
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        paintTrayBoard(g,game,width,TrayLayer::live);
    }
    bool clickTrayEditor(Game& game,float x,float y,int width){
        const art::TrayLayout layout(game);
        if(inside(trayTools(3,width),x,y) && !game.inventory.trayPositions.empty()){
            game.inventory.trayPositions.clear();selectedTrays.clear();game.dirty=true;note.clear();return true;
        }
        if(layout.pages>1 && inside(trayTools(4,width),x,y)){
            game.trayPage=(layout.page+1)%layout.pages;selectedTrays.clear();game.dirty=true;return true;
        }
        if(selectedTrays.empty())return false;
        const int change=inside(trayTools(0,width),x,y)?-1:inside(trayTools(1,width),x,y)?1:0;
        const bool flip=inside(trayTools(2,width),x,y);
        if(!change && !flip)return false;
        art::TrayMoves moves;
        for(int id:selectedTrays){
            if(!layout.visible[id])return false;
            auto p=layout.positions[id];p.layer+=change;
            if(!p.valid())return false;
            if(flip)p.flipped=!p.flipped;
            moves.emplace(id,p);
        }
        if(!layout.canMove(moves)){note=msg::trayPlacementBlocked.wide();return false;}
        layout.saveMoves(game,moves);note.clear();return true;
    }
    bool trayRightClick(const Game& game,float x,float y,int width,int height){
        if(!trayEditor(game) || dragTray>=0)return false;
        const art::TrayLayout layout(game);
        const auto point=settingsPoint(x,y,width,height);
        const auto board=trayBoard(layout,width,game);
        if(!inside(board.rect,point.X,point.Y))return false;
        const int id=layout.hit(board.point(point));
        if(id<0)selectedTrays.clear();
        else if(!selectedTrays.erase(id))selectedTrays.insert(id);
        note.clear();return true;
    }
    bool pointerDown(const Game& game,float x,float y,int width,int height,double now){
        cancelPointer();pointerStart=sweepPoint={x,y};
        if(trayEditor(game)){
            const art::TrayLayout layout(game);
            const auto point=settingsPoint(x,y,width,height);
            const auto board=trayBoard(layout,width,game);
            if(!inside(board.rect,point.X,point.Y))return false;
            dragTray=layout.hit(board.point(point));
            if(!selectedTrays.count(dragTray)){
                selectedTrays.clear();
                if(dragTray>=0)selectedTrays.insert(dragTray);
            }
            note.clear();holdConsumed=true;
            return true;
        }
        if((game.kitchenTab!=1 && game.kitchenTab!=2)||y<top(game)||y>=height-48)return false;
        const auto items=entries(game);
        for(int n=0;n<int(items.size());++n)
            if(inside(card(game,n,width),x,y) && game.inventory.owned[game.foodHandle(items[n].id)]){
                heldTray=items[n].id;heldSince=now;return true;
            }
        return false;
    }
    bool tickTrayHold(const Game& game,double now){
        if(heldTray<0 || now-heldSince<.5)return false;
        if((game.kitchenTab==1 || game.kitchenTab==2) && heldTray<ingredientCount() &&
           game.inventory.owned[game.foodHandle(heldTray)]){
            trayBatch=true;traySelection.insert(ingredient(heldTray).id);
            heldTray=-1;sweepingTrays=holdConsumed=true;note.clear();return true;
        }
        cancelPointer();return false;
    }
    bool tickTrayEffects(const Game& game,double now){
        const bool held=tickTrayHold(game,now);
        if(traySettles.empty())return held;
        traySettleTime=now;
        for(auto i=traySettles.begin();i!=traySettles.end();){
            if(now-i->second.started>=art::TraySettle::duration)i=traySettles.erase(i);
            else ++i;
        }
        ++traySettleFrame;
        return held || trayEditor(game);
    }

    // Track the segment between pointer events so fast drags visit the cards they cross.
    static bool crossesTrayCard(const RectF& card,PointF start,PointF end){
        float enter=0.f,leave=1.f;
        auto clip=[&](float from,float to,float low,float high){
            const float delta=to-from;
            if(delta==0.f)return from>=low && from<high;
            float entry=(low-from)/delta,exit=(high-from)/delta;
            if(entry>exit)std::swap(entry,exit);
            enter=std::max(enter,entry);
            leave=std::min(leave,exit);
            return enter<leave;
        };
        return clip(start.X,end.X,card.X,card.X+card.Width) &&
               clip(start.Y,end.Y,card.Y,card.Y+card.Height);
    }

    bool sweepTrays(const Game& game,PointF to,int width,int height){
        const auto start=sweepPoint;
        sweepPoint=to;
        if(start.X==to.X && start.Y==to.Y)return false;
        bool changed=false;
        const auto items=entries(game);
        for(int i=0;i<int(items.size());++i){
            const int id=items[i].id;
            if(!game.inventory.owned[game.foodHandle(id)])continue;
            auto visible=card(game,i,width);
            const float bottom=std::min(float(height-48),visible.Y+visible.Height);
            visible.Y=std::max(top(game),visible.Y);
            visible.Height=bottom-visible.Y;
            if(visible.Height<=0.f || inside(visible,start.X,start.Y))continue;
            if(inside(visible,to.X,to.Y) || crossesTrayCard(visible,start,to)){
                toggleTraySelection(id);
                changed=true;
            }
        }
        return changed;
    }

    void toggleTraySelection(int id){
        const auto& key=ingredient(id).id;
        if(!traySelection.erase(key))traySelection.insert(key);
    }

    bool pointerMove(const Game& game,float x,float y,int width,int height,double now){
        const bool activated=tickTrayHold(game,now);
        if(sweepingTrays)return sweepTrays(game,{x,y},width,height) || activated;
        if(heldTray>=0 && std::hypot(x-pointerStart.X,y-pointerStart.Y)>8.f){
            heldTray=-1;holdConsumed=true;
        }
        if(dragTray<0 || !trayEditor(game))return false;
        const art::TrayLayout layout(game);
        if(!layout.visible[dragTray]){cancelPointer();return true;}
        const auto board=trayBoard(layout,width,game);
        const auto point=settingsPoint(x,y,width,height);
        const auto start=settingsPoint(pointerStart.X,pointerStart.Y,width,height);
        const auto delta=board.point(point)-board.point(start);
        const int dx=int(std::lround(delta.x/(2*art::trayStepX)+delta.y/(2*art::trayStepY)));
        const int dy=int(std::lround(delta.y/(2*art::trayStepY)-delta.x/(2*art::trayStepX)));
        // Keeping the saved position on the grid makes placement deterministic, but a whole
        // grid cell is ~20px: without the remainder the tray sits still while the cursor moves.
        // Paint the sub-cell remainder and snap only the stored position.
        const kitchen::Vec residual{delta.x-float(dx-dy)*art::trayStepX,delta.y-float(dx+dy)*art::trayStepY};
        art::TrayMoves moves;
        if(dx || dy)for(int id:selectedTrays){
            auto p=layout.positions[id];p.gx+=dx;p.gy+=dy;moves.emplace(id,p);
        }
        const bool within=inside(board.rect,point.X,point.Y);
        // Visibility sampling scans every tray face. The layout cannot change between two events
        // with the same target, so reuse the last verdict instead of rescanning on every pixel.
        const bool valid=within && (moves.empty() || (moves!=dragMoves?layout.canMove(moves):dragValid));
        if(moves==dragMoves && valid==dragValid &&
           residual.x==dragResidual.x && residual.y==dragResidual.y)return false;
        if(valid && moves!=dragMoves){
            ++trayDragStep;
            for(int id:selectedTrays){
                const auto previous=dragMoves.find(id),next=moves.find(id);
                const auto from=dragValid && previous!=dragMoves.end()?previous->second:layout.positions[id];
                const auto to=next!=moves.end()?next->second:layout.positions[id];
                if(from==to || (isWet(id) && ingredient(id).wet==plugins::Wet::liquid))continue;
                const bool rising=to.gx+to.gy<from.gx+from.gy || to.layer>from.layer;
                const auto step=trayDragStep+std::uint32_t(id);
                if(!rising && step%4!=0)continue;
                const auto active=traySettles.find(id);
                if(active!=traySettles.end() && now-active->second.started<.35)continue;
                traySettles[id]={now,step%3==0};
                traySettleTime=now;
                ++traySettleFrame;
            }
        }
        dragResidual=residual;dragValid=valid;dragMoves=std::move(moves);return true;
    }
    bool pointerUp(Game& game,float x,float y,int width,int height,double now){
        pointerMove(game,x,y,width,height,now);
        if(dragTray>=0 && !dragMoves.empty()){
            if(dragValid)art::TrayLayout(game).saveMoves(game,dragMoves);
            else note=msg::trayPlacementBlocked.wide();
        }
        const bool consumed=holdConsumed;
        cancelPointer();return consumed;
    }
    void paintBiasSettings(Graphics& g,const Game& game,int width){
        text(g,msg::nextBatchPreferenceTitle.wide(),38,183,width-76.f,19,0x51443A,true,31);
        text(g,msg::preferenceOddsExplanation.wide(),40,226,width-80.f,12,0x8C7A64,false,30);
        const float w=(width-80.f)/4;
        for(int n=0;n<4;++n){const float x=40+n*w;const bool selected=game.biasChance==biasRates[n];
            art::roundBox(g,selected?0xEEE5C9:0xFFFCF2,x,270,w-10,87,10);
            art::oval(g,biasColors[n],x+17,289,14,14);
            text(g,msg::percent.format(biasRates[n]),x+43,282,w-59,23,0x51443A,true,35);
            text(g,selected?msg::selected.wide():msg::choose.wide(),x+17,326,w-27,12,0x8C7A64,false,22);
        }
        std::wstring goal=game.preferredSlot>=0?taste::dishes[game.preferredSlot]:(game.favorite>=0?ingredient(game.favorite).name.c_str():(game.focusedStall>=0?taste::names[game.focusedStall]:msg::none.wide()));
        text(g,msg::currentPreference.format(goal),40,388,width-80.f,15,0x67563F,true,30);
        button(g,{40,433,225,34},msg::clearFavorite.wide());
        text(g,msg::preferenceTargetsHint.wide(),40,490,width-80.f,12,0x8C7A64,false,26);
        text(g,msg::preferenceCycleHint.wide(),40,523,width-80.f,11.5f,0x8C7A64,false,36);
        text(g,msg::soupChanceTitle.wide(),40,556,width-350.f,12.5f,0x51443A,true,24);
        button(g,alternateSoupToggle(width),(game.alternateSoup?msg::alternateSoupOn:msg::alternateSoupOff).wide(),game.alternateSoup);
        text(g,(game.alternateSoup?msg::alternateSoupExplanation:msg::soupChanceExplanation).wide(),40,583,width-80.f,10.5f,0x8C7A64,false,26);
        for(int n=0;n<4;++n){
            const int chance=soupRates[n];const auto box=soupChanceChoice(n,width);
            button(g,box,msg::soupChanceValue.format(chance),!game.alternateSoup && game.soupChance==chance,!game.alternateSoup);
        }
    }
static std::vector<std::wstring> details(const plugins::PackInfo& p,int width){
        std::vector<std::wstring> lines;
        auto add=[&](std::wstring value){
            size_t n=std::max(18,(width-110)/13);
            while(!value.empty()){lines.push_back(value.substr(0,n));value.erase(0,n);}
        };
        add(json_min::wide(p.author.name+"   "+p.author.url));add(json_min::wide(p.key+"   "+p.license));
        add(json_min::wide(p.path.u8string()));add(json_min::wide(p.error));add(p.description);
        return lines;
    }
    void paintPlugins(Graphics& g,const Game& game,int width){
        auto& packs=game.registry->packs;
        button(g,{25,178,170,34},msg::pluginFolder.wide());button(g,{207,178,144,34},msg::pluginReload.wide());
        text(g,msg::pluginOrder.wide(),27,222,width-56.f,13);
        text(g,note,30,606,width-60.f,13,0x805436,false,40);
        if(packs.empty())return;
        packIndex=std::clamp(packIndex,0,int(packs.size())-1);
        auto& p=packs[packIndex];
        art::roundBox(g,0xFFFCF2,23,256,width-46.f,274,12);
        auto title=p.name.empty()?json_min::wide(p.path.filename().u8string()):p.name;
        text(g,title+L"   "+json_min::wide(p.version.str()),40,270,width-85.f,18,0x51443A,true);
        auto status=!p.error.empty()?msg::pluginFailed:p.shadowed?msg::pluginShadowed:p.core?msg::pluginRequired:p.enabled?msg::pluginEnabled:msg::pluginDisabled;
        text(g,std::wstring(p.builtin?msg::pluginBuiltin.wide():msg::pluginUser.wide())+L"   ·   "+status.wide(),40,303,width-80.f,14,p.error.empty()?0x527257:0xA44430);
        auto lines=details(p,width);int pages=std::max(1,(int(lines.size())+4)/5);detailPage%=pages;
        for(int i=0;i<5&&detailPage*5+i<int(lines.size());++i)text(g,lines[detailPage*5+i],40,334+i*23,width-85.f,12,0x51443A,false,23);
        if(pages>1)button(g,{width-178.f,448,130,27},msg::pluginMore.wide());
        if(!p.core&&!p.key.empty()&&!p.shadowed){
            button(g,{40,484,110,31},p.enabled?msg::pluginDisable.wide():msg::pluginEnable.wide());
            button(g,{162,484,150,31},msg::pluginLower.wide());button(g,{324,484,150,31},msg::pluginHigher.wide());
        }
        button(g,{25,548,115,32},msg::pluginPrevious.wide());text(g,msg::pluginPage.format(packIndex+1,packs.size()),163,554,180);
        button(g,{width-145.f,548,115,32},msg::pluginNext.wide());
    }
    bool clickPlugins(Game& game,float x,float y,int width){
        note.clear();auto& r=*game.registry;
        if(inside({25,178,170,34},x,y)){folderRequested=true;return false;}
        if(inside({207,178,144,34},x,y)){reloadRequested=true;return true;}
        int n=int(r.packs.size());if(!n)return false;
        packIndex=std::clamp(packIndex,0,n-1);
        if(inside({25,548,115,32},x,y)||inside({width-145.f,548,115,32},x,y)){packIndex=(packIndex+(x<150?n-1:1))%n;detailPage=0;return true;}
        if(inside({width-178.f,448,130,27},x,y)){++detailPage;return true;}
        auto& p=r.packs[packIndex];
        if(p.core||p.key.empty()||p.shadowed)return false;
        auto prefs=r.preferences;
        auto it=std::find_if(prefs.begin(),prefs.end(),[&](auto& v){return v.key==p.key;});
        if(it==prefs.end())return false;
        if(inside({40,484,110,31},x,y))it->enabled=!it->enabled;
        else{
            int dir=inside({162,484,150,31},x,y)?-1:inside({324,484,150,31},x,y)?1:0;
            if(!dir)return false;
            int j=packIndex+dir;
            while(j>=0&&j<n&&(r.packs[j].core||r.packs[j].shadowed||r.packs[j].key.empty()))j+=dir;
            if(j<0||j>=n)return false;
            auto other=std::find_if(prefs.begin(),prefs.end(),[&](auto& v){return v.key==r.packs[j].key;});
            if(other==prefs.end())return false;
            std::iter_swap(it,other);packIndex=j;
        }
        pending=std::move(prefs);reloadRequested=true;return true;
    }

    void paintSettings(Graphics& g,const Game& game,int width,int height,bool omitLiveTrays){
        const float fit=regionFit(height);const art::ScopedGraphicsState state(g);
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        const auto& input=game.controls;
        button(g,{25,130,135,30},msg::controls.wide(),settingsPage==0);
        button(g,{172,130,135,30},msg::favoriteOdds.wide(),settingsPage==1);
        button(g,trayEditorTab(),msg::trayLayoutTitle.wide(),settingsPage==3);
        if(settingsPage==3){paintTrayEditor(g,game,width,omitLiveTrays);return;}
        if(settingsPage==2){paintPlugins(g,game,width);return;}
        if(settingsPage==1){paintBiasSettings(g,game,width);return;}
        art::roundBox(g,0xFFFCF2,22,170,width-44.f,143,11);
        text(g,msg::howToToss.wide(),38,181,190,15,0x51443A,true,25);
        button(g,{40,215,190,33},msg::mouse.wide(),input.toss==TossControl::mouse);
        button(g,{242,215,190,33},msg::keyboard.wide(),input.toss==TossControl::keyboard);
        button(g,{444,215,270,33},msg::mouseAndKeyboard.wide(),input.toss==TossControl::both);
        text(g,msg::tossKeyLabel.format(keycode::label(input.key)),40,263,285,14,0x67563F,true,28);
        button(g,{334,258,246,33},capturingKey?msg::waitingForKey.wide():msg::setTossKey.wide(),capturingKey);
        text(g,msg::keyboardTossInstructions.wide(),40,291,width-80.f,10.5f,0x8C7A64,false,20);
        art::roundBox(g,0xFFFCF2,22,327,width-44.f,112,11);
        text(g,msg::clickToAddIngredients.wide(),38,338,width-76.f,15,0x51443A,true,25);
        const float cell=(width-100.f)/3;
        for(int n=0;n<3;++n){const float x=42+n*cell;const bool checked=(input.mouseAdd&(1u<<n))!=0;
            art::roundBox(g,checked?0x75815D:0xEAE5D8,x,374,21,21,4);
            if(checked){art::line(g,0xFFFEF5,2,x+4,384,x+9,389);art::line(g,0xFFFEF5,2,x+9,389,x+17,379);}
            const wchar_t* names[]={msg::leftButton.wide(),msg::rightButton.wide(),msg::middleButton.wide()};text(g,names[n],x+31,373,cell-40,14,0x67563F,false,26);
        }
        text(g,msg::mouseSeasoningInstructions.wide(),40,407,width-80.f,11,0x8C7A64,false,22);
        art::roundBox(g,0xFFFCF2,22,453,width-44.f,131,11);
        text(g,msg::mouseTossGesture.wide(),38,465,260,15,0x51443A,true,25);
        button(g,gestureChoice(0,width),msg::steadyBackAndForth.wide(),input.gesture==MouseGesture::uniform);
        button(g,gestureChoice(1,width),msg::slowPushQuickPull.wide(),input.gesture==MouseGesture::slowFast);
        text(g,msg::mouseGestureInstructions.wide(),40,554,width-80.f,11,0x8C7A64,false,24);
        art::roundBox(g,0xEEE6D4,16,611,width-32.f,32,8);
        text(g,note.empty()?msg::testTossInstructions.wide():note,26,618,width-190.f,11.5f,0x7F705A,false,23);
        button(g,{width-145.f,614,115,26},msg::useDefaults.wide());
    }
    void paintStalls(Graphics& g,const Game& game,int width,int height){
        {
            const art::ScopedGraphicsState content(g);
            g.SetClip(RectF(0,122,width,height-48.f-122.f));
            g.TranslateTransform(0,-scroll);
            paintStallCanvas(g,game,width);
        }
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        std::wstring status=note.empty()?msg::regionalRecipeDiscoveryHint.wide():note;
        if(note.empty() && game.preferredSlot>=0)status=msg::nextTrayPreference.format(taste::dishes[game.preferredSlot], game.biasChance);
        text(g,status,26,height-32.f,width-200.f,11.5f,0x7F705A,false,24);
        button(g,{width-169.f,height-35.f,34,25},msg::previousPage.wide());
        text(g,msg::regionPageNumber.format(game.stallPage+1,taste::stallCount),width-126.f,height-32.f,49,12,0x74654D,true,23);
        button(g,{width-66.f,height-35.f,34,25},msg::nextPage.wide());
    }
    void paintStallCanvas(Graphics& g,const Game& game,int width){
        const int s=game.stallPage,n=game.stallDone(s),goal=taste::stallGoal[s];
        const float nav=(width-40.f)/taste::stallCount;
        for(int stall=0;stall<taste::stallCount;++stall){
            const float x=20+stall*nav;const bool active=game.stallDisplayed(stall);
            art::roundBox(g,s==stall?0x766043:0xE9DFC9,x,128,nav-6,41,7);
            text(g,taste::shortNames[stall].wide(),x+10,130,nav-20,13,s==stall?0xFFFAEE:0x51443A,s==stall,21);
            art::oval(g,active?0x98AD70:0xBEB6A4,x+11,155,5,5);
            text(g,active?msg::readyToCook.wide():msg::noTraysOut.wide(),x+22,150,nav-30,10,s==stall?0xEFE5CF:0x8C7A64,false,17);
        }
        text(g,taste::names[s].wide(),23,178,width-250.f,18,0x51442F,true,26);
        text(g,msg::cookbookProgress.format(std::count_if(game.dishServings.begin(),game.dishServings.end(),[](int x){return x>0;}),taste::count),width-200.f,177,180,12,0x8C7A64);
        const float progressWidth=std::max(70.f,width-338.f);
        const bool claimed=(game.claimedStallRewards&(1u<<s))!=0;
        if(game.stallUnlocked(s)){
            art::roundBox(g,0xDED9C5,24,210,progressWidth,10,5);
            if(n)art::roundBox(g,0x8AA26A,24,210,std::max(5.f,progressWidth*n/goal),10,5);
            text(g,msg::stallGoalProgress.format(n,goal),progressWidth+33,203,100,13,0x728154,true,25);
            button(g,{width-224.f,204,204,29},claimed?msg::giftAlreadyClaimed.wide():(n==goal?msg::claimGift.wide():msg::regionalGiftRequirement.format(goal,goal)),n==goal,!claimed);
            text(g,taste::giftNames[s].wide(),width-224.f,235,204,10.5f,0x8C7A64,false,20);
        }else{
            // A closed stall has nothing to collect yet, so the bar and the gift give way to
            // the one thing that opens it.
            art::roundBox(g,0xDED9C5,24,210,progressWidth,10,5);
            text(g,msg::stallLockedHint.format(game.stallGateName(s)),progressWidth+33,203,width-338.f-progressWidth,13,0x9A8A6C,true,25);
        }
        button(g,{22,237,137,31},game.focusedStall==s?msg::stopFocusing.wide():msg::focusThisRegion.wide(),game.focusedStall==s);
        if(!game.stallDisplayed(s))button(g,{169,237,220,31},game.ownsStallIngredient(s)?msg::setOutLocalSeasonings.wide():msg::shopLocalSeasonings.wide());
        std::wstring tickets;for(int i=0;i<ingredientCount();++i)if(taste::seasoningStall(ingredient(i).seasonGroup)==s){if(!tickets.empty())tickets+=msg::ingredientSeparator.wide();tickets+=ingredient(i).name;}
        text(g,msg::regionalIngredients.format(tickets),24,275,width-48.f,11.5f,0x8C7A64,false,20);
        for(int slot=0;slot<taste::stallSlots[s];++slot){
            const int id=taste::dishAt(s,slot);const bool unlocked=game.dishServings[id]>0;
            const bool extra=s==0&&slot==14;
            const bool preferred=game.preferredSlot==id;const auto box=stallSlotBox(slot,width);
            art::roundBox(g,unlocked?(preferred?0xF1E7C9:(extra?0xF6EFDC:0xFFFCF2)):0xDAD8D0,box.X,box.Y,box.Width,box.Height,9);
            if(preferred){Pen border(art::rgb(biasColor(game.biasChance)),1.8f);g.DrawRectangle(&border,box.X+2,box.Y+2,box.Width-4,box.Height-4);}
            {
                const art::ScopedGraphicsState iconState(g);
                g.TranslateTransform(box.X+box.Width/2,box.Y+52);
                g.ScaleTransform(.62f,.62f);
                if(unlocked){
                    const auto visual=taste::iconAmounts(id,game.dishFirst[id]);
                    const auto& original=game.dishFirst[id];
                    const auto& staples=game.dishStaples[id];
                    const auto sizes=taste::isWrapper(taste::potBase(staples))?game.cookbookWrapSizes(original):Game::WrapSizes{};
                    art::servedDish(g,&visual,nullptr,staples,36,taste::stallOf(id)==1,90.f,&original,sizes);
                }else{
                    art::image(g,game.registry->prop(plugins::Prop::locked),255,100);
                }
            }
            const float cell=box.Width;
            if(extra)text(g,msg::extraSlot.wide(),box.X+box.Width-40,box.Y+6,36,10,0x9A8A6C,true,16);
            text(g,unlocked?taste::dishes[id]:msg::locked.wide(),box.X+8,box.Y+84,cell-16,unlocked?12.5f:12.f,unlocked?0x574735:0x807D72,true,20);
            const std::wstring detail=unlocked?msg::servingCount.format(game.dishServings[id]):taste::hints[id].wide();
            text(g,detail,box.X+8,box.Y+103,cell-16,10.f,unlocked?0x75815D:0x8B877A,false,26);
            const auto target=stallSlotPreference(slot,width);
            art::roundBox(g,unlocked?(preferred?0x766043:0xEEE6D6):(preferred?0xBAB6A8:0xC9C6BC),target.X,target.Y,target.Width,target.Height,5);
            text(g,preferred?msg::preferenceRate.format(game.biasChance):msg::favorDish.wide(),target.X+8,target.Y+3,target.Width-15,10.5f,preferred && unlocked?0xFFF8E7:0x665D4D,preferred,21);
        }
    }
    void icon(Graphics& g,const Game& game,const art::TrayLayout& layout,Entry entry,RectF bounds) const{
        const art::ScopedGraphicsState clip(g);
        g.SetClip(bounds,CombineModeIntersect);
        const float cx=bounds.X+bounds.Width/2,cy=bounds.Y+bounds.Height/2;
        if(entry.kind==Kind::staple){
            auto& a=staple(entry.id).icon;g.TranslateTransform(cx,cy);
            if(a.svg){float scale=std::min(70.f/a.box[2],65.f/a.box[3]);g.ScaleTransform(scale,scale);g.TranslateTransform(-a.box[0]-a.box[2]/2,-a.box[1]-a.box[3]/2);}
            art::image(g,a,255,64,58);
        }else if(entry.kind==Kind::pot){
            auto& a=propArt(game,"core:prop/saucepan-purchase");g.TranslateTransform(cx,cy);
            if(a.svg){float scale=std::min(70.f/a.box[2],65.f/a.box[3]);g.ScaleTransform(scale,scale);g.TranslateTransform(-a.box[0]-a.box[2]/2,-a.box[1]-a.box[3]/2);}
            art::image(g,a,255,64,58);
        }else if(entry.kind==Kind::item && game.kitchenTab!=3){
            const auto& p=layout.trays[entry.id];g.TranslateTransform(cx,cy-5);
            const float zoom=1.55f/p.scale;g.ScaleTransform(zoom,zoom);g.TranslateTransform(-p.center.x,-p.center.y-4);
            art::tray(g,p,entry.id,game.biasedIngredient(entry.id),true,0,game.biasChance);
        }else{
            auto k=shelfFor(wardrobe);auto h=handle(game,entry);auto& r=*game.registry;
            g.TranslateTransform(cx,cy);
            if(k==plugins::Kind::wok){
                auto& appearance=r[h];kitchen::Motion neutral;art::Bowl bowl(neutral,appearance);g.ScaleTransform(.52f,.52f);g.TranslateTransform(-190,-232);
                art::wokInterior(g,bowl,appearance);art::wokFront(g,bowl,appearance);
            }else if(k==plugins::Kind::spatula){g.TranslateTransform(26,-20);art::spatula(g,r[h]);}
            else{
                auto& body=r[k==plugins::Kind::character?h:game.inventory.slot(plugins::Kind::character)];
                kitchen::Motion neutral;art::HeadSurface head(neutral,body.rig?*body.rig:character::active());GraphicsPath face;head.outline(face);
                g.ScaleTransform(.32f,.32f);g.TranslateTransform(-191,-120);
                std::unique_ptr<art::MeshDrawing> worn;
                art::dressedCat(g,body,k==plugins::Kind::hat&&h!=plugins::invalid?&r[h]:nullptr,false,head,face,{},{},false,&worn);
            }
        }
    }
    void paint(Graphics& g, const Game& game, int width, int height, bool omitLiveTrays=false) {
        constrain(game, height);
        paintHeader(g, game, width);
        if (game.kitchenTab == 4) {
            paintStalls(g, game, width, height);
            return;
        }
        if (game.kitchenTab == 5) {
            paintSettings(g, game, width, height, omitLiveTrays);
            return;
        }
        paintFilters(g, game, width);
        const auto items = entries(game);
        paintCards(g, game, width, height, items);
        paintFooter(g, game, width, height, items.size());
    }
private:
    void paintHeader(Graphics& g, const Game& game, int width) const {
        g.Clear(art::rgb(0xF7F1E3));g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        text(g,msg::kitchenTitle.wide(),22,15,200,28,0x42382F,true,42);
        text(g,msg::kitchenSubtitle.wide(),24,53,width-240.f,12,0x8C7A64,false,20);
        art::roundBox(g,0xEEE0B7,width-205.f,22,183,35,11);
        text(g,msg::coinCount.format(game.coins),width-193.f,29,164,15,0x75572C,true);
        const float tabWidth=(width-40.f)/6;
        for(int i=0;i<6;++i){
            std::wstring label=tabs[i].wide();
            if(i==4){
                const auto unlocked=std::count_if(game.dishServings.begin(),game.dishServings.end(),[](int n){return n>0;});
                label=msg::cookbookTabProgress.format(label,unlocked,taste::count);
            }
            button(g,{20+i*tabWidth,80,tabWidth-6,36},label,i==game.kitchenTab);
        }
    }
    void paintFilters(Graphics& g, const Game& game, int width) const {
        if(game.kitchenTab==0){
            constexpr i18n::Message labels[]={msg::oneAtATimeInOrder,msg::oneAtATimeAtRandom};const float w=(width-40.f)/2;
            for(int i=0;i<2;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),i==int(game.stapleMode));
            text(g,msg::baseSelectionInstructions.wide(),22,174,width-44.f,12,0x8C7A64,false,20);
        }else if(game.kitchenTab==1){
            text(g,msg::traySelectionInstructions.wide(),22,140,width-44.f,13,0x8C7A64);
        }else if(game.kitchenTab==2){
            constexpr i18n::Message labels[]={msg::all,msg::everydayStaples,msg::meatSeafood,msg::specialties};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),foodGroup==i-1);
            text(g,msg::searchIngredients.wide(),22,185,83,13,0x67563F,true,24);
            const auto box=searchBox(width);art::roundBox(g,0xFFFCF2,box.X,box.Y,box.Width,box.Height,7);
            text(g,foodSearch.empty()?msg::ingredientSearchExamples.wide():foodSearch,box.X+8,185,box.Width-16,13,foodSearch.empty()?0xA2957F:0x51443A,false,23);
            button(g,clearSearchBox(width),msg::clear.wide());
        }else if(game.kitchenTab==3){
            constexpr i18n::Message labels[]={msg::cats,msg::hats,msg::woks,msg::spatulas};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),wardrobe==i);
        }
    }
    void paintCards(Graphics& g, const Game& game, int width, int height, const std::vector<Entry>& items) const {
        const art::TrayLayout layout(game);
        const art::ScopedGraphicsState content(g);
        g.SetClip(RectF(16,top(game)-1,width-32.f,height-48-top(game)+1));
        if(game.kitchenTab==2 && items.empty())text(g,msg::ingredientSearchEmpty.wide(),30,top(game)+35,width-60.f,15,0x8C7A64,false,35);
        for(int i=0;i<int(items.size());++i){
            auto r=card(game,i,width);if(r.Y+r.Height<top(game) || r.Y>height-48)continue;
            const auto e=items[i];bool on=false,owned=true,gated=false;std::wstring name,description;
            if(e.kind==Kind::staple){
                on=game.selectedStaples.contains(e.id);owned=game.ownsStaple(e.id);
                gated=!owned && !game.stapleForSale(e.id);
                name=staple(e.id).name;description=staple(e.id).description;
            }else if(e.kind==Kind::pot){
                owned=game.ownsSaucepan();on=owned;name=msg::saucepan.wide();description=msg::saucepanDescription.wide();
            }else if(e.kind==Kind::base){
                on=baseOn(game,e.id);name=msg::noHat.wide();description=msg::defaultAppearanceDescription.wide();
            }else{
                auto h=handle(game,e);const auto& d=(*game.registry)[h];on=game.inventory.wearing(h);
                owned=on || game.inventory.owned[game.purchaseFor(h)];name=d.name;description=d.description;
                if(d.kind==plugins::Kind::wok)description=msg::wokTierDetails.format(d.tier+1,game.panTier(),capacityText(game));
                if(d.kind==plugins::Kind::spatula)description=msg::spatulaTierDetails.format(d.tier+1,game.spatulaTier(),game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0),game.spatulaTier()==3?5:(game.spatulaTier()==2?3:0),(game.spatulaTier()-1)*15);
            }
            const bool bulkSelected=trayBatch && e.kind==Kind::item &&
                                    traySelection.count(ingredient(e.id).id)!=0;
            art::roundBox(g,bulkSelected?0xE5D1A8:gated?0xEFECE4:(on?0xE7EACF:0xFFFCF2),r.X,r.Y,r.Width,r.Height,11);
            if(i==focus){Pen border(art::rgb(0xC9BB9B),1);g.DrawRectangle(&border,r.X+1,r.Y+1,r.Width-2,r.Height-2);}
            {
                const bool checked=trayBatch?bulkSelected:on;
                art::roundBox(g,checked?0x75815D:0xEAE5D8,r.X+12,r.Y+14,20,20,4);
                if(checked){art::line(g,0xFFFEF5,2.1f,r.X+17,r.Y+24,r.X+21,r.Y+28);art::line(g,0xFFFEF5,2.1f,r.X+21,r.Y+28,r.X+28,r.Y+19);}
            }
            icon(g,game,layout,e,{r.X+29,r.Y+24,88,r.Height-28});
            text(g,name,r.X+123,r.Y+12,r.Width-143,16,0x483E32,true,25);
            text(g,description,r.X+123,r.Y+41,r.Width-140,11.5f,0x8B7A63,false,34);
            if(e.kind==Kind::staple && !owned){
                if(gated)text(g,msg::saucepanRequired.wide(),r.X+r.Width-122,r.Y+r.Height-30,120,12,0xA39785,true,22);
                else button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},msg::unlockPrice.format(staple(e.id).price),false,game.coins>=staple(e.id).price);
            }else if(e.kind==Kind::pot){
                if(owned)text(g,game.soupRemaining>0?msg::saucepanBoiling.format(int(std::ceil(game.soupRemaining))):msg::owned.wide(),r.X+123,r.Y+r.Height-30,170,12,game.soupRemaining>0?0xB0763A:0x728154,true,22);
                else button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},msg::unlockPrice.format((*game.registry)[game.saucepanHandle()].price),false,game.coins>=(*game.registry)[game.saucepanHandle()].price);
            }else if(e.kind==Kind::item){
                const auto& d=(*game.registry)[game.purchaseFor(handle(game,e))];
                if(!owned && d.giftRegion>=0){const int source=d.giftRegion;text(g,msg::regionUnlockCondition.format(taste::shortNames[source]),r.X+123,r.Y+r.Height-32,r.Width-137,11,0xA39785);}
                else if(!owned)button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},msg::buyPrice.format(d.price),false,game.coins>=d.price);
                else text(g,on?(d.kind==plugins::Kind::ingredient?msg::onTheCounter.wide():msg::equipped.wide()):msg::owned.wide(),r.X+123,r.Y+r.Height-30,160,12,on?0x728154:0xA2957F);
                if(game.kitchenTab!=3 && owned){
                    const bool biased=game.biasedIngredient(e.id);art::oval(g,biased?biasColor(game.biasChance):0xC1B8A6,r.X+r.Width-26,r.Y+17,10,10);
                    if(biased)text(g,msg::percent.format(game.biasChance),r.X+r.Width-67,r.Y+12,40,11,0x8C7A64,true,23);
                }
            }else text(g,e.kind==Kind::staple?(on?msg::baseSelected.wide():msg::unselected.wide()):(on?msg::inUse.wide():msg::availableByDefault.wide()),r.X+123,r.Y+r.Height-30,170,12,on?0x728154:0xA2957F);
        }
    }
    void paintFooter(Graphics& g, const Game& game, int width, int height, std::size_t itemCount) const {
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        const art::TrayLayout layout(game);
        if(trayBatch){
            text(g,msg::trayBatchCount.format(traySelection.size()),26,height-31.f,width-548.f,12,0x67563F,true,24);
            button(g,trayBatchButton(0,width,height),msg::showTrayBatch.wide(),false,!traySelection.empty());
            button(g,trayBatchButton(1,width,height),msg::hideTrayBatch.wide(),false,!traySelection.empty());
            button(g,trayBatchButton(2,width,height),msg::cancelTrayBatch.wide());
            if(layout.pages>1)button(g,{width-526.f,height-39.f,170,32},msg::trayPage.format(layout.page+1,layout.pages));
            return;
        }
        std::wstring footer=note;
        if(footer.empty()){
            if(game.kitchenTab==0)footer=msg::currentAndSelectedStaples.format(stapleText(game.potStaples), stapleText(game.selectedStaples));
            else if(game.kitchenTab==2 && !foodSearch.empty())footer=msg::searchResultCount.format(itemCount);
            else if(game.kitchenTab==1 || game.kitchenTab==2)footer=msg::trayBatchHelp.wide();
            else if(game.kitchenTab==3 && wardrobe==2)footer=msg::permanentWokStats.format(game.panTier(),capacityText(game),heavyRewardCoins[game.panTier()]);
            else if(game.kitchenTab==3 && wardrobe==3)footer=msg::permanentSpatulaStats.format(game.spatulaTier(), game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0), (game.spatulaTier()-1)*15);
            else footer=msg::purchaseAndPlacementHint.wide();
        }
        bool pages=layout.pages>1&&(game.kitchenTab==1||game.kitchenTab==2);
        text(g,footer,26,height-32.f,width-(pages?230.f:52.f),11.5f,0x7F705A,false,24);
        if(pages)button(g,{width-200.f,height-39.f,181,32},msg::trayPage.format(layout.page+1,layout.pages));
    }
public:
    bool activate(Game& game,Entry e,bool star=false){
        note.clear();
        if(trayBatch){
            if(e.kind!=Kind::item || !game.inventory.owned[game.foodHandle(e.id)])return false;
            toggleTraySelection(e.id);
            return false;
        }
        if(e.kind==Kind::pot){
            if(game.ownsSaucepan()){note=msg::owned.wide();return false;}
            if(!game.buySaucepan()){note=msg::insufficientCoinsForBase.wide();return false;}
            note=msg::saucepanBought.wide();return true;
        }
        if(e.kind==Kind::staple){
            if(!game.ownsStaple(e.id)){
                if(!game.stapleForSale(e.id)){note=msg::saucepanRequired.wide();return false;}
                if(!game.buyStaple(e.id)){note=msg::insufficientCoinsForBase.wide();return false;}
                note=msg::baseUnlocked.wide();return true;
            }
            if(!game.toggleStaple(e.id)){note=msg::lastBaseRequired.wide();return false;}
            note=msg::baseSelectionSaved.wide();return true;
        }
        if(e.kind==Kind::base){
            game.inventory.reset(shelfFor(e.id));
            game.dirty=true;return true;
        }
        if(star){
            if(!game.prefer(e.id)){note=msg::placeTrayBeforeFavoring.wide();return false;}
            return true;
        }
        const auto h=handle(game,e),purchase=game.purchaseFor(h);
        const int source=(*game.registry)[purchase].giftRegion;
        if(source>=0 && !game.inventory.owned[purchase] && !game.inventory.wearing(h)){setTab(game,4);game.stallPage=source;note=msg::regionalGiftHint.format(taste::stallGoal[source]);return true;}
        if(!game.select(h)){note=msg::insufficientCoinsForItem.wide();return false;}
        return true;
    }
    bool click(Game& game,float x,float y,int width,int height){
        const float tabWidth=(width-40.f)/6;
        if(y>=80 && y<116 && x>=20 && x<width-20){setTab(game,int((x-20)/tabWidth));return true;}
        if(trayBatch){
            for(int n=0;n<3;++n)if(inside(trayBatchButton(n,width,height),x,y)){
                if(n<2 && traySelection.empty())return false;
                const bool changed=n<2 && game.setTraysShown(traySelection,n==0);
                exitTrayMode(game);return changed;
            }
        }
        if((game.kitchenTab==1||game.kitchenTab==2)&&inside({width-(trayBatch?526.f:200.f),height-39.f,181,32},x,y)){
            art::TrayLayout layout(game);if(layout.pages>1){game.trayPage=(layout.page+1)%layout.pages;game.dirty=true;return true;}
        }
        if(game.kitchenTab==5){
            const auto p=settingsPoint(x,y,width,height);x=p.X;y=p.Y;
            if(inside({25,130,135,30},x,y) || inside({172,130,135,30},x,y)){settingsPage=x<170?0:1;capturingKey=false;note.clear();return false;}
            if(inside(trayEditorTab(),x,y)){openTrayEditor(game);return false;}
            if(settingsPage==3)return clickTrayEditor(game,x,y,width);
            if(settingsPage==2)return clickPlugins(game,x,y,width);
            if(settingsPage==1){
                const float w=(width-80.f)/4;
                for(int n=0;n<4;++n)if(inside({40+n*w,270,w-10,87},x,y)){game.setBiasChance(biasRates[n]);note=msg::preferenceRateSet.format(game.biasChance);return true;}
                if(inside({40,433,225,34},x,y)){game.clearBias();note=msg::favoriteCleared.wide();return true;}
                if(inside(alternateSoupToggle(width),x,y)){game.alternateSoup=!game.alternateSoup;game.dirty=true;return true;}
                if(!game.alternateSoup)
                    for(int n=0;n<4;++n)if(inside(soupChanceChoice(n,width),x,y)){game.soupChance=soupRates[n];game.dirty=true;note=msg::soupChanceValue.format(game.soupChance);return true;}
                return false;
            }
            if(inside({40,215,190,33},x,y)){game.controls.toss=TossControl::mouse;capturingKey=false;game.dirty=true;note=msg::mouseTossingIsOn.wide();return true;}
            if(inside({242,215,190,33},x,y)){game.controls.toss=TossControl::keyboard;capturingKey=false;game.dirty=true;note=msg::keyboardTossEnabled.format(keycode::label(game.controls.key));return true;}
            if(inside({444,215,270,33},x,y)){game.controls.toss=TossControl::both;capturingKey=false;game.dirty=true;note=msg::dualTossEnabled.format(keycode::label(game.controls.key));return true;}
            if(inside({334,258,246,33},x,y)){capturingKey=true;note=msg::chooseTossKey.wide();return false;}
            for(int n=0;n<2;++n)if(inside(gestureChoice(n,width),x,y)){game.controls.gesture=n==0?MouseGesture::uniform:MouseGesture::slowFast;capturingKey=false;game.dirty=true;note=n==0?msg::uniformGestureSelected.wide():msg::slowPushGestureSelected.wide();return true;}
            for(int n=0;n<3;++n)if(inside({42+n*(width-100.f)/3,367,(width-100.f)/3-10,39},x,y)){game.controls.mouseAdd^=1u<<n;game.dirty=true;note=msg::ingredientMouseButtonsSaved.wide();return true;}
            if(inside({width-145.f,614,115,26},x,y)){game.controls={};capturingKey=false;game.dirty=true;note=msg::defaultControlsRestored.wide();return true;}
            return false;
        }
        if(game.kitchenTab==4){
            if(inside({width-169.f,height-35.f,34,25},x,y)){flipStall(game,-1);return true;}
            if(inside({width-66.f,height-35.f,34,25},x,y)){flipStall(game,1);return true;}
            if(y<122 || y>=height-48)return false;
            y+=scroll;
            const int s=game.stallPage;
            for(int slot=0;slot<taste::stallSlots[s];++slot)
                if(inside(stallSlotPreference(slot,width),x,y)){
                    const int id=taste::dishAt(s,slot);game.preferDish(id);
                    note=game.preferredSlot>=0?msg::dishPreferenceSet.format(taste::dishes[id], game.biasChance):msg::dishFavoriteCleared.wide();
                    return true;
                }
            if(y>=128 && y<169 && x>=20 && x<width-20){game.stallPage=std::clamp(int((x-20)/((width-40.f)/taste::stallCount)),0,taste::stallCount-1);game.dirty=true;scroll=0;note.clear();return true;}
            if(inside({22,237,137,31},x,y)){game.focusStall(s);note=game.focusedStall==s?msg::regionFocusEnabled.wide():msg::regionFocusCleared.wide();return true;}
            if(!game.stallDisplayed(s) && inside({169,237,220,31},x,y))return guideStall(game,s);
            if(inside({width-224.f,204,204,29},x,y)){if(game.claimStall(s)){note=msg::regionGiftClaimed.format(taste::giftNames[s]);return true;}return false;}
            return false;
        }
        if(y>=130 && y<166 && x>=20 && x<width-20){
            if(game.kitchenTab==0){game.setMode(StapleMode(std::clamp(int((x-20)/((width-40.f)/2)),0,1)));note=msg::cookingModeSaved.wide();return true;}
            int count=game.kitchenTab==4?8:4,index=std::clamp(int((x-20)/((width-40.f)/count)),0,count-1);
            if(game.kitchenTab==2)foodGroup=index-1;
            else if(game.kitchenTab==3)wardrobe=index;
            else return false;
            scroll=0;focus=0;note.clear();return false;
        }
        if(game.kitchenTab==2 && inside(clearSearchBox(width),x,y)){search(L"");return false;}
        if(y<top(game) || y>=height-48)return false;
        auto items=entries(game);
        for(int i=0;i<int(items.size());++i){
            const auto r=card(game,i,width);if(!inside(r,x,y))continue;
            focus=i;const auto e=items[i];
            const auto buyBox=RectF{r.X+r.Width-122,r.Y+r.Height-34,110,27};
            if(e.kind==Kind::staple && !game.ownsStaple(e.id) && !inside(buyBox,x,y))return false;
            if(e.kind==Kind::item){
                const auto h=handle(game,e),purchase=game.purchaseFor(h);
                if((*game.registry)[purchase].giftRegion<0 && !game.inventory.owned[purchase] &&
                   !game.inventory.wearing(h) && !inside(buyBox,x,y))return false;
            }
            if(e.kind==Kind::pot && !game.ownsSaucepan() && !inside(buyBox,x,y))return false;
            return activate(game,e,e.kind==Kind::item && game.kitchenTab!=3 && x>r.X+r.Width-44 && y<r.Y+38);
        }
        return false;
    }
    bool key(Game& game,unsigned key,int height){
        if(key==keycode::escape)return exitTrayMode(game);
        if(game.kitchenTab==4 && (key==keycode::left || key==keycode::right)){flipStall(game,key==keycode::right?1:-1);return true;}
        if(key==keycode::left || key==keycode::right){setTab(game,(game.kitchenTab+(key==keycode::right?1:5))%6);return true;}
        auto items=entries(game);if(items.empty())return false;
        if(key==keycode::up || key==keycode::down){
            focus=std::clamp(focus+(key==keycode::down?2:-2),0,int(items.size())-1);
            const float y=top(game)+(focus/2)*rowHeight(game);
            if(y-scroll<top(game))scroll=int(y-top(game));
            if(y-scroll+rowHeight(game)>height-48)scroll=int(y+rowHeight(game)-(height-48));
            constrain(game,height);return false;
        }
        if(key==keycode::space || key==keycode::enter)return activate(game,items[std::clamp(focus,0,int(items.size())-1)]);
        return false;
    }
};
}
