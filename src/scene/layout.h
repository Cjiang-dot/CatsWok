#pragma once
#include "core/svg_asset.h"
#include "core/catmesh_runtime.h"
#include "core/game.h"
#include "core/head_projection.h"
#include "character.h"

namespace art {
using kitchen::faceX;
using kitchen::eyeY;
inline constexpr int width = 384, height = 422;

struct TrayPlacement { kitchen::Vec center; float scale=1.f; bool mirrored=false; };
inline float trayScale(int id){return ingredient(id).trayScale;}

inline constexpr float trayStepX=20.4f,trayStepY=10.2f,trayDepth=12.24f;
inline constexpr kitchen::Vec trayOrigin{18.f,106.f};
using TrayFace=std::array<kitchen::Vec,4>;
using TrayFaces=std::array<TrayFace,3>;
inline constexpr int trayLength(const TrayPosition& p){return p.flipped?1:2;}
inline constexpr int trayWidth(const TrayPosition& p){return p.flipped?2:1;}
inline kitchen::Vec trayCorner(const TrayPosition& p){
    return trayOrigin+kitchen::Vec{(p.gx-p.gy)*trayStepX,(p.gx+p.gy)*trayStepY-p.layer*trayDepth};
}
inline TrayFaces trayFaces(const TrayPosition& p){
    const auto a=trayCorner(p),u=kitchen::Vec{trayStepX,trayStepY}*float(trayLength(p)),
               v=kitchen::Vec{-trayStepX,trayStepY}*float(trayWidth(p));
    const auto b=a+u,c=a+u+v,d=a+v,down=kitchen::Vec{0, trayDepth};
    return {{{a,b,c,d},{d,c,c+down,d+down},{c,b,b+down,c+down}}};
}
inline int traySortKey(const TrayPosition& p){return p.layer*20000+(p.gx+p.gy)*80+p.gx;}
inline bool trayContains(const TrayFace& face,kitchen::Vec point){
    bool positive=false,negative=false;
    for(size_t i=0;i<face.size();++i){
        const auto a=face[i],edge=face[(i+1)%face.size()]-a,d=point-a;
        const float cross=edge.x*d.y-edge.y*d.x;
        positive|=cross>.001f;negative|=cross<-.001f;
    }
    return !(positive&&negative);
}
inline bool trayOccupies(const TrayPosition& a,const TrayPosition& b){
    return a.layer==b.layer && a.gx<b.gx+trayLength(b) && b.gx<a.gx+trayLength(a) &&
           a.gy<b.gy+trayWidth(b) && b.gy<a.gy+trayWidth(a);
}
// Use the same painter order as the editor. Sample the open top of each tray before accepting
// a placement, including the two vertical sides of every tray drawn in front of it.
inline bool traysVisible(std::vector<TrayPosition> positions){
    std::stable_sort(positions.begin(),positions.end(),[](const auto& a,const auto& b){return traySortKey(a)<traySortKey(b);});
    std::vector<TrayFaces> faces;
    for(const auto& p:positions)faces.push_back(trayFaces(p));
    for(size_t i=0;i<faces.size();++i){
        const auto& top=faces[i][0];
        bool visible=false;
        for(int v=0;v<10 && !visible;++v)for(int u=0;u<10 && !visible;++u){
            const auto point=top[0]+(top[1]-top[0])*((u+.5f)/10)+(top[3]-top[0])*((v+.5f)/10);
            visible=std::none_of(faces.begin()+i+1,faces.end(),[&](const auto& cover){
                return std::any_of(cover.begin(),cover.end(),[&](const auto& face){return trayContains(face,point);});
            });
        }
        if(!visible)return false;
    }
    return true;
}
inline bool trayFits(const TrayPosition& candidate,const std::vector<TrayPosition>& others){
    if(!candidate.valid() || std::any_of(others.begin(),others.end(),[&](const auto& p){return trayOccupies(candidate,p);}))
        return false;
    auto positions=others;
    positions.push_back(candidate);
    return traysVisible(std::move(positions));
}
inline TrayPosition traySlot(bool seasoning,int index){
    static constexpr TrayPosition main[]={
        {0,0},{2,0},{0,1},{2,1},{0,2},{2,2},{0,3},{2,3},
        {1,1,1},{1,2,1},{2,1,2},{2,2,2,true},{-3,4},{-3,5},{-3,4,1,true}
    };
    static constexpr TrayPosition small[]={{5,5},{7,5},{6,5,1}};
    static constexpr TrayPosition scatter[]={{7,4},{8,5},{9,4},{10,5},{8,6}};
    TrayPosition p;
    if(index<int(std::size(main)))p=main[index];
    else if(seasoning && index<18)p=small[index-15];
    else if(!seasoning && index<20)p=scatter[index-15];
    else{
        const int extra=index-(seasoning?18:20),row=extra/3,col=extra%3;
        p={ (seasoning?-9:10)+row+col*2, (seasoning?7:-3)+row };
    }
    if(!seasoning){p.gx+=13;p.gy-=13;}
    return p;
}
inline TrayPosition nearestTraySlot(TrayPosition wanted,const std::vector<TrayPosition>& others){
    if(trayFits(wanted,others))return wanted;
    for(int radius=1;radius<=TrayPosition::gridLimit*2;++radius)
        for(int dx=-radius;dx<=radius;++dx){
            const int dy=radius-std::abs(dx);
            for(int sign:{-1,1}){
                auto p=wanted;p.gx+=dx;p.gy+=sign*dy;
                if(trayFits(p,others))return p;
                if(!dy)break;
            }
        }
    return wanted;
}
using TrayMoves=std::map<int,TrayPosition>;
struct TrayLayout {
    static constexpr int capacity=Inventory::traysPerPage;
    std::vector<TrayPosition> positions;
    std::vector<TrayPlacement> trays;
    std::vector<int> order;
    std::vector<bool> visible;
    int page=0,pages=1;
    explicit TrayLayout(const Game& game):TrayLayout(game,game.trayPage){}
    TrayLayout(const Game& game,int requestedPage){
        struct Cache {
            std::shared_ptr<const plugins::ContentRegistry> registry;
            std::vector<int> order;
            std::map<plugins::ContentId,TrayPosition> positions;
            std::map<int,TrayLayout> pages;
        };
        static thread_local Cache cache;
        const auto& sorted=game.inventory.trayOrder;
        pages=std::max(1,(int(sorted.size())+capacity-1)/capacity);
        page=std::clamp(requestedPage,0,pages-1);
        if(cache.registry!=game.registry || cache.order!=sorted || cache.positions!=game.inventory.trayPositions){
            cache.registry=game.registry;cache.order=sorted;cache.positions=game.inventory.trayPositions;
            cache.pages.clear();
        }
        if(auto found=cache.pages.find(page);found!=cache.pages.end()){*this=found->second;return;}
        positions.resize(ingredientCount());trays.resize(ingredientCount());visible.resize(ingredientCount());
        order.assign(sorted.begin()+page*capacity,sorted.begin()+std::min(int(sorted.size()),(page+1)*capacity));
        std::vector<TrayPosition> occupied;
        for(int i:order){
            auto found=game.inventory.trayPositions.find(ingredient(i).id);
            if(found!=game.inventory.trayPositions.end() && trayFits(found->second,occupied)){
                visible[i]=true;positions[i]=found->second;occupied.push_back(found->second);
            }
        }
        int slots[2]{};
        for(int i:order){
            const bool left=isSeasoning(i);
            const auto wanted=traySlot(left,slots[left]++);
            if(!visible[i]){
                positions[i]=nearestTraySlot(wanted,occupied);
                occupied.push_back(positions[i]);visible[i]=true;
            }
            const auto& p=positions[i];
            const auto top=trayFaces(p)[0];
            trays[i]={(top[0]+top[2])*.5f,1.f,p.flipped};
        }
        sort();
        cache.pages.emplace(page,*this);
    }
    void sort(){std::stable_sort(order.begin(),order.end(),[&](int a,int b){return traySortKey(positions[a])<traySortKey(positions[b]);});}
    int hit(kitchen::Vec point) const {
        for(auto it=order.rbegin();it!=order.rend();++it)
            for(const auto& face:trayFaces(positions[*it]))if(trayContains(face,point))return *it;
        return -1;
    }
    bool canMove(const TrayMoves& moves) const {
        for(const auto& [id,p]:moves)
            if(id<0 || id>=int(visible.size()) || !visible[id] || !p.valid())return false;
        std::vector<TrayPosition> result;
        for(int id:order){
            const auto found=moves.find(id);
            const auto& p=found==moves.end()?positions[id]:found->second;
            if(std::any_of(result.begin(),result.end(),[&](const auto& other){return trayOccupies(p,other);}))return false;
            result.push_back(p);
        }
        return traysVisible(std::move(result));
    }
    bool canMove(int id,const TrayPosition& p) const{return canMove({{id,p}});}
    void saveMoves(Game& game,const TrayMoves& moves) const {
        for(int tray:order){
            const auto found=moves.find(tray);
            game.inventory.trayPositions[ingredient(tray).id]=found==moves.end()?positions[tray]:found->second;
        }
        game.dirty=true;
    }
    void saveMove(Game& game,int id,const TrayPosition& p) const {
        saveMoves(game,{{id,p}});
    }
};
struct SceneLayout {int width=art::width,height=art::height,offsetX=0,offsetY=0;};
// Scene coordinates of the soup pot's centre. The pot's own body sits 15.4 units right of
// its viewBox centre because of the handle, so the body lands on (93.5,320). The pot art is
// 460x300 and is drawn as wide as the soup bowl it serves into, 132 units.
inline constexpr kitchen::Vec saucepanSpot{78, 320};
inline constexpr float saucepanWidth=132.f,saucepanHeight=132.f*300.f/460.f;
// The pot sits below the trays, so the window has to reach past its base or it is cut off.
inline void includeSaucepan(character::Bounds& window,const Game& game){
    if(!game.ownsSaucepan())return;
    window.left=std::min(window.left,saucepanSpot.x-saucepanWidth/2-2);
    window.right=std::max(window.right,saucepanSpot.x+saucepanWidth/2+2);
    window.top=std::min(window.top,saucepanSpot.y-saucepanHeight/2-2);
    window.bottom=std::max(window.bottom,saucepanSpot.y+saucepanHeight/2+2);
}
inline void includeTrays(character::Bounds& window,const TrayLayout& layout){
    for(int id:layout.order)for(const auto& face:trayFaces(layout.positions[id]))for(auto p:face)
        character::include(window,{faceX+(p.x-faceX)*.92f,240+(p.y-218)*.92f},16.f);
}
inline SceneLayout frameScene(character::Bounds window){
    const int padding=int(std::ceil(-window.left));
    const int above=int(std::ceil(-window.top));
    return {int(std::ceil(window.right))+padding,int(std::ceil(window.bottom))+above,padding,above};
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible,character::Bounds window){
    window.bottom=std::max(window.bottom,receiptVisible?520.f:float(height));
    includeTrays(window,TrayLayout(game));
    includeSaucepan(window,game);
    return frameScene(window);
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible,const character::Skin& skin){
    return sceneLayout(game,receiptVisible,skin.window);
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible=false){
    return sceneLayout(game,receiptVisible,character::selected(game));
}

inline character::Bounds equipmentBounds(const Game& game,const character::Skin& skin){
    auto window=skin.window;
    for(auto h:{game.inventory.slot(plugins::Kind::character),game.inventory.slot(plugins::Kind::hat)}){
        if(h==plugins::invalid)continue;
        const auto& entry=(*game.registry)[h];
        if(entry.mesh){
            const auto b=entry.mesh->bounds;
            character::include(window,{b.left,b.top},0);
            character::include(window,{b.right,b.bottom},0);
        }else if(entry.kind==plugins::Kind::hat && (entry.style==plugins::Style::plain||entry.style==plugins::Style::santa)){
            for(auto image:{&entry.art,&entry.back})
                if(*image)character::include(window,{faceX,eyeY},image->hatRadius()+12);
        }
    }
    return window;
}

inline SceneLayout obsSceneLayout(const Game& game){
    const auto& skin=character::selected(game);
    auto window=equipmentBounds(game,skin);
    // Reserve ear and head motion up front, including rigs wider or taller than the base cat.
    window.top-=24.f*std::max({1.f,skin.faceRadius.x/82.f,skin.faceRadius.y/62.f});
    window.bottom=std::max(window.bottom,520.f);
    const TrayLayout first(game,0);
    includeTrays(window,first);
    for(int page=1;page<first.pages;++page)includeTrays(window,TrayLayout(game,page));
    includeSaucepan(window,game);
    return frameScene(window);
}
// Interaction geometry is independent of the tray illustration.
inline constexpr std::array<kitchen::Vec,6> trayHull{{{-27,-4},{-9,-14.4f},{27,6.4f},{25,17},{8,27},{-25,7}}};
inline const svg_asset::Asset* trayArt(){return plugins::content().prop(plugins::Prop::tray).svg.get();}
inline int hitTray(const Game& game,float sceneX,float sceneY){
    return TrayLayout(game).hit({(sceneX-faceX)/.92f+faceX,(sceneY-240)/.92f+218});
}

}
