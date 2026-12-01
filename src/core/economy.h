#pragma once
#include "food_catalog.h"

inline constexpr int staplePrices[]={0,20,50,70,100,35};
enum class FirstReward {bonusCoins,unlockCosmetic};
// Entitlements are recorded independently until their artwork is available.
constexpr unsigned stallWokReward=1,shrimpHoodReward=2,crabHoodReward=4,chiliHoodReward=8;
inline constexpr unsigned allCosmeticRewards=15;
inline const wchar_t* cosmeticRewardName(unsigned reward){
    switch(reward){case stallWokReward:return L"大排档铁锅";case shrimpHoodReward:return L"大虾头套";
    case crabHoodReward:return L"螃蟹头套";case chiliHoodReward:return L"小红椒头套";default:return L"";}
}
struct RecipeReward {int base,bonus;FirstReward first;unsigned cosmetic;const wchar_t* flavor;};
inline constexpr RecipeReward recipeRewards[]={
    {10,20,FirstReward::bonusCoins,0,L"干干爽爽、白白净净的，只有一点点咸味，是米饭本来的香。"},
    {12,20,FirstReward::bonusCoins,0,L"绿绿的小圈圈，冲冲的又香香的，呼出的气都是绿味儿。"},
    {15,20,FirstReward::bonusCoins,0,L"黄黄的、软乎乎、暖烘烘，像咬了一口小云朵。"},
    {12,20,FirstReward::bonusCoins,0,L"嘶哈——咬到红红的啦！好辣好烫，嘴巴要冒小火苗了！"},
    {12,20,FirstReward::bonusCoins,0,L"咸咸香香还带点甜。咦，白米饭怎么变黑黑的啦？"},
    {12,20,FirstReward::bonusCoins,0,L"绿叶子闻起来怪怪的，又有点香香的……小猫皱了下鼻子，又舔了一口。"},
    {12,20,FirstReward::bonusCoins,0,L"咔嚓咔嚓，脆脆的水水的，白白长长还顶着小黄帽。"},
    {15,20,FirstReward::bonusCoins,0,L"油润润的红肉肉，咸咸甜甜，嚼嚼嚼，越嚼越香。"},
    {18,30,FirstReward::bonusCoins,0,L"软软的黄蛋蛋碰上绿葱葱，热乎乎的，吃着好安心哦。"},
    {18,30,FirstReward::bonusCoins,0,L"软蛋蛋里偷偷藏着小红辣！又香又嘶哈，停不下来。"},
    {18,30,FirstReward::bonusCoins,0,L"黑亮亮的酱裹着甜肉肉，油香油香的，碗底也想舔干净。"},
    {18,30,FirstReward::bonusCoins,0,L"咔嚓脆脆的，还有股清清凉凉的草香，像在咬小风。"},
    {20,30,FirstReward::bonusCoins,0,L"一口脆脆，一口软软，这碗里到底藏了多少种味道呀？"},
    {32,40,FirstReward::bonusCoins,0,L"油汪汪的，香迷糊啦！软蛋蛋、甜肉肉、绿葱葱，还有冲冲的蒜味。"},
    {42,40,FirstReward::bonusCoins,0,L"黑亮亮的，又酸又辣！嫩肉肉配脆酸豆豆和蛋蛋，口水都要流下来啦。"},
    {45,40,FirstReward::bonusCoins,0,L"宽宽滑溜溜，黑亮又鲜甜！嫩肉肉、脆芽芽和嫩黄黄，好香的大排档味。"},
    {38,40,FirstReward::bonusCoins,0,L"细细长长，红红黑黑、香香辣辣，带着好闻的香料气，肉丝脆芽配蛋蛋，嗦完嘴唇烫烫的。"},
    {48,40,FirstReward::bonusCoins,0,L"粉粉弯弯的肉肉QQ弹弹，配软蛋蛋、绿菜菜和蒜香，鲜鲜甜甜是大海的味道吗？"},
    {30,40,FirstReward::bonusCoins,0,L"卷卷面油亮亮，咸鲜里带着香料和辣香！蛋蛋、粉肉丁配绿青菜，夜宵摊好热闹。"},
    {50,40,FirstReward::bonusCoins,0,L"嘴巴麻麻的，又酸又辣！黑亮软Q的小肉圈配酸豆豆，一边哈气一边还要吃。"},
    {35,40,FirstReward::bonusCoins,0,L"软软糯糯，油润鲜甜！白片片配嫩肉丝和绿菜菜，哎呀，粘住小牙啦。"},
    {68,0,FirstReward::unlockCosmetic,crabHoodReward,L"红红壳壳里好鲜好甜！糯年糕挂满黑黑蒜香油汁和绿葱葱，耳朵都竖起来了！"},
    {30,40,FirstReward::bonusCoins,0,L"酱香浓浓的，还有醋酸酸和蒜香！饼丝丝、肉丝、包菜配脆芽芽，嚼着真踏实。"},
    {25,40,FirstReward::bonusCoins,0,L"焦香香的饼丝裹着黄蛋蛋和嫩葱丝，带点香料香，还有微微的酸，这是回家的味道吗？"},
    {15,20,FirstReward::bonusCoins,0,L"卷卷的、弹弹的、焦香香，吸溜吸溜，怎么炒都好吃。"},
    {15,20,FirstReward::bonusCoins,0,L"细细长长，滑溜溜又韧韧的，哧溜一下，差点甩到小鼻子上！"},
    {15,20,FirstReward::bonusCoins,0,L"宽宽扁扁，滑滑软软，裹着香汁像小被子盖在舌头上。"},
    {15,20,FirstReward::bonusCoins,0,L"白白胖胖、软软糯糯的，咬下去QQ甜甜，黏着牙齿不肯走。"},
    {15,20,FirstReward::bonusCoins,0,L"干香香的，一条一条很有嚼头，嚼嚼嚼，越嚼越甜。"},
    {20,30,FirstReward::bonusCoins,0,L"咦，怎么又软又滑又弹的？锅里是不是住进好多好朋友呀？"},
};
static_assert(std::size(recipeRewards)==recipeCount,"Every normal recipe needs its reward and flavor");
inline constexpr const wchar_t* spicyDishName=L"魔鬼喷火炒饭";
inline constexpr const wchar_t* spicyDishFlavor=L"呜哇！！全都是红红的辣辣的！嘶哈嘶哈，快给小猫拿水水！";
inline bool isSpicyDish(const Portions& p){
    const long long spicy=1LL*p[chilli]+p[chiliOil]+p[pickledPepper]+p[pepperPowder];
    const long long total=std::accumulate(p.begin(),p.end(),0LL);
    return spicy>=24 && spicy*100>=total*85;
}
struct ServingReward {
    int base=0,bonus=0,heavy=0,tier=0,extras=0,amountTier=0;
    int aroma=0,region=-1,slot=-1;
    unsigned completedRegions=0;
    unsigned cosmetics=0;
    bool secret=false;
    std::int64_t total() const{return std::int64_t(base)+extras+bonus+heavy+aroma;}
};
struct AddOnFee {
    int volume=0,quality=0,tier=0;
    int total() const{return std::min(30,volume+quality);}
};
inline constexpr const wchar_t* addOnNames[]={L"",L"小加料",L"料足",L"满满加料",L"豪华爆料",L"堆山爆料"};
inline AddOnFee addOnFee(const Portions& p){
    const long long amount=std::accumulate(p.begin(),p.end(),0LL);
    const int tier=amount==0?0:(amount<24?1:(amount<48?2:(amount<96?3:(amount<144?4:5))));
    constexpr int volumeFees[]={0,2,4,7,11,15};
    int basic=0,premium=0;
    for(int k=0;k<ingredientCount;++k)if(p[k]>0){
        const int price=catalog[k].price;
        if(price==150)premium+=6;
        else if(price>=95 && price<=110)premium+=3;
        else if(price>=10 && price<=75)++basic;
    }
    return {volumeFees[tier],std::min(15,std::min(5,basic/2)+premium),tier};
}
inline int heavyRewardTier(int milliseconds){return milliseconds<=0?0:(milliseconds<3000?1:(milliseconds<4500?2:3));}
inline constexpr int heavyRewardCoins[]={0,8,15,25};
inline constexpr const wchar_t* heavyRewardNames[]={L"",L"重锅",L"重锅大份",L"重锅特大份"};
