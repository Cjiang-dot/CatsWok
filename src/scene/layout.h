#pragma once
#include "core/svg_asset.h"
#include "catswok_svg_assets.inc"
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
constexpr float trayScale(int id) { return id == salt ? 1.28f : 1.4f; }

struct TrayLayout {
    std::array<TrayPlacement, ingredientCount> trays{};
    std::array<int, ingredientCount> order{};

    explicit TrayLayout(ItemMask displayed) {
        constexpr int first[] = {scallion, soy, salt, chilli, egg, sausage, cilantro, sprouts};
        std::iota(order.begin(), order.end(), 0);
        std::copy(std::begin(first), std::end(first), order.begin());
        int leftCount = 0, rightCount = 0;
        for (int id : order) {
            if (displayed & ingredientBit(id)) ++(isSeasoning(id) ? leftCount : rightCount);
        }
        int left = 0, right = 0;
        for (int id : order) {
            const bool seasoning = isSeasoning(id);
            int slot = 0;
            if (displayed & ingredientBit(id)) slot = seasoning ? left++ : right++;
            trays[id] = traySlot(seasoning, slot, trayScale(id), seasoning ? leftCount : rightCount);
        }
        std::iota(order.begin(), order.end(), 0);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return trays[a].center.y < trays[b].center.y; });
    }
};

struct SceneLayout {int width=art::width,height=art::height,offsetX=0,offsetY=0;};
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible,character::Bounds window){
    const TrayLayout layout(game.equipped);
    float left=window.left,right=window.right,top=window.top;
    float bottom=std::max(window.bottom,receiptVisible?520.f:float(height));
    for(int id=0;id<ingredientCount;++id)if(game.displayed(id)){
        const auto& p=layout.trays[id];
        left=std::min(left,faceX+(p.center.x-30*p.scale-faceX)*.92f-8);
        right=std::max(right,faceX+(p.center.x+30*p.scale-faceX)*.92f+8);
        bottom=std::max(bottom,240+(p.center.y+30*p.scale-218)*.92f+8);
    }
    const int padding=int(std::ceil(-left));
    const int above=int(std::ceil(-top));
    return {int(std::ceil(right))+padding,int(std::ceil(bottom))+above,padding,above};
}
inline SceneLayout sceneLayout(const Game& game,bool receiptVisible=false,const character::Skin& skin=character::active()){
    return sceneLayout(game,receiptVisible,skin.window);
}
// Clockwise around the outside, starting at the left end of the rim.
inline constexpr auto* trayAsset=svg_asset::compiled::find("serving/ingredient-tray");
static_assert(trayAsset && trayAsset->count==16 && trayAsset->layers[0].count==7,"ingredient tray SVG layer mismatch");
inline constexpr auto trayHull=[]{
    std::array<kitchen::Vec,6> hull{};
    for(std::size_t i=0;i<hull.size();++i){
        const auto& p=trayAsset->layers[0].commands[i].p;
        hull[i]={p[0],p[1]};
    }
    return hull;
}();

inline int hitTray(const Game& game,float sceneX,float sceneY){
    const TrayLayout layout(game.equipped);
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
