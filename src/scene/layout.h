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
    explicit TrayLayout(const Game& game):trays(ingredientCount()),visible(ingredientCount()){
        for(int i=0;i<ingredientCount();++i){
            bool left=isSeasoning(i);
            trays[i]=traySlot(left,0,trayScale(i),1);
        }
        const auto& sorted=game.inventory.trayOrder;
        pages=std::max(1,(int(sorted.size())+capacity-1)/capacity);
        page=std::clamp(game.trayPage,0,pages-1);
        order.assign(sorted.begin()+page*capacity,sorted.begin()+std::min(int(sorted.size()),(page+1)*capacity));
        int counts[2]{},slots[2]{};
        for(int i:order)++counts[isSeasoning(i)];
        for(int i:order){bool left=isSeasoning(i);visible[i]=true;trays[i]=traySlot(left,slots[left]++,trayScale(i),counts[left]);}
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){return trays[a].center.y<trays[b].center.y;});
    }
};
struct SceneLayout {int width=art::width,height=art::height,offsetX=0,offsetY=0;};
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible,character::Bounds window){
    const TrayLayout layout(game);
    float left=window.left,right=window.right,top=window.top;
    float bottom=std::max(window.bottom,receiptVisible?520.f:float(height));
    for(int id:layout.order){
        const auto& p=layout.trays[id];
        left=std::min(left,faceX+(p.center.x-30*p.scale-faceX)*.92f-8);
        right=std::max(right,faceX+(p.center.x+30*p.scale-faceX)*.92f+8);
        top=std::min(top,240+(p.center.y-30*p.scale-218)*.92f-8);
        bottom=std::max(bottom,240+(p.center.y+30*p.scale-218)*.92f+8);
    }
    const int padding=int(std::ceil(-left));
    const int above=int(std::ceil(-top));
    return {int(std::ceil(right))+padding,int(std::ceil(bottom))+above,padding,above};
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible,const character::Skin& skin){
    return sceneLayout(game,receiptVisible,skin.window);
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible=false){
    return sceneLayout(game,receiptVisible,character::selected(game));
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
