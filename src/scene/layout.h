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

struct TrayPlacement { kitchen::Vec center; float scale; bool mirrored; };
// A herringbone lattice: alternate rows turn a box's short end against its
// neighbour's long side. Columns taper outwards like the edge of a pixel circle.
constexpr int trayInnerRows(int count){
    int rows=1;
    while(((rows+1)/2)*((rows+1)/2)<count)rows+=2;
    return rows;
}
constexpr TrayPlacement traySlot(bool seasoning,int slot,float scale,int count){
    int rows=trayInnerRows(count),column=0;
    while(slot>=rows){slot-=rows;rows=std::max(1,rows-2);++column;}
    const int row=slot==0?0:((slot+1)/2)*(slot%2?1:-1);
    const bool turn=row%2!=0;
    const float x=78.f-column*74.f-(turn?37.f:0.f);
    const float y=204.f+row*40.f;
    return {{seasoning?x:380.f-x,y},scale,seasoning?turn:!turn};
}
inline float trayScale(int id){return ingredient(id).trayScale;}
struct TrayLayout {
    static constexpr int capacity=Inventory::traysPerPage;
    std::vector<TrayPlacement> trays;
    std::vector<int> order;
    std::vector<bool> visible;
    int page=0,pages=1;
    explicit TrayLayout(const Game& game):TrayLayout(game,game.trayPage){}
    TrayLayout(const Game& game,int requestedPage):trays(ingredientCount()),visible(ingredientCount()){
        for(int i=0;i<ingredientCount();++i){
            bool left=isSeasoning(i);
            trays[i]=traySlot(left,0,trayScale(i),1);
        }
        const auto& sorted=game.inventory.trayOrder;
        pages=std::max(1,(int(sorted.size())+capacity-1)/capacity);
        page=std::clamp(requestedPage,0,pages-1);
        order.assign(sorted.begin()+page*capacity,sorted.begin()+std::min(int(sorted.size()),(page+1)*capacity));
        int counts[2]{},slots[2]{};
        for(int i:order)++counts[isSeasoning(i)];
        for(int i:order){bool left=isSeasoning(i);visible[i]=true;trays[i]=traySlot(left,slots[left]++,trayScale(i),counts[left]);}
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){return trays[a].center.y<trays[b].center.y;});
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
    for(int id:layout.order){
        const auto& p=layout.trays[id];
        window.left=std::min(window.left,faceX+(p.center.x-30*p.scale-faceX)*.92f-8);
        window.right=std::max(window.right,faceX+(p.center.x+30*p.scale-faceX)*.92f+8);
        window.top=std::min(window.top,240+(p.center.y-30*p.scale-218)*.92f-8);
        window.bottom=std::max(window.bottom,240+(p.center.y+30*p.scale-218)*.92f+8);
    }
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
        }else if(entry.kind==plugins::Kind::hat && entry.style==plugins::Style::plain){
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
    const TrayLayout layout(game);
    float x=(sceneX-faceX)/.92f+faceX,y=(sceneY-240)/.92f+218;
    // Frontmost visible box wins at shared edges. Test its actual convex silhouette.
    for(auto it=layout.order.rbegin();it!=layout.order.rend();++it){
        int id=*it;
        if(!game.displayed(id))continue;
        const auto& p=layout.trays[id];
        float dx=(x-p.center.x)/p.scale*(p.mirrored?-1:1),dy=(y-p.center.y)/p.scale;
        bool inside=true;
        for(size_t j=0;j<std::size(trayHull);++j){
            auto a=trayHull[j],b=trayHull[(j+1)%std::size(trayHull)];
            if((b.x-a.x)*(dy-a.y)<(b.y-a.y)*(dx-a.x)){inside=false;break;}
        }
        if(inside)return id;
    }
    return -1;
}

}
