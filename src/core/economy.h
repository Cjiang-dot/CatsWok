#pragma once
#include "core/messages.h"
#include "food_catalog.h"

inline constexpr int staplePrices[]={0,20,50,70,100,35};
enum class FirstReward {bonusCoins,unlockCosmetic};
// Entitlements are recorded independently until their artwork is available.
constexpr unsigned stallWokReward=1,shrimpHoodReward=2,crabHoodReward=4,chiliHoodReward=8;
inline constexpr unsigned allCosmeticRewards=15;
inline const wchar_t* cosmeticRewardName(unsigned reward){
    switch(reward){case stallWokReward:return msg::streetStallIronWok.wide();case shrimpHoodReward:return msg::jumboShrimpHood.wide();
    case crabHoodReward:return msg::crabHood.wide();case chiliHoodReward:return msg::littleChiliHood.wide();default:return L"";}
}
struct RecipeReward {int base,bonus;FirstReward first;unsigned cosmetic;i18n::Message flavor;};
inline constexpr RecipeReward recipeRewards[]={
    {10,20,FirstReward::bonusCoins,0,msg::plainFriedRiceTastingNote},
    {12,20,FirstReward::bonusCoins,0,msg::scallionFriedRiceTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::goldenEggFriedRiceTastingNote},
    {12,20,FirstReward::bonusCoins,0,msg::birdsEyeChiliFriedRiceTastingNote},
    {12,20,FirstReward::bonusCoins,0,msg::soySauceFriedRiceTastingNote},
    {12,20,FirstReward::bonusCoins,0,msg::cilantroFriedRiceTastingNote},
    {12,20,FirstReward::bonusCoins,0,msg::beanSproutFriedRiceTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::lapCheongFriedRiceTastingNote},
    {18,30,FirstReward::bonusCoins,0,msg::scallionAndEggFriedRiceTastingNote},
    {18,30,FirstReward::bonusCoins,0,msg::chiliAndEggFriedRiceTastingNote},
    {18,30,FirstReward::bonusCoins,0,msg::soyGlazedSausageRiceTastingNote},
    {18,30,FirstReward::bonusCoins,0,msg::cilantroSproutRiceTastingNote},
    {20,30,FirstReward::bonusCoins,0,msg::houseSpecialFriedRiceTastingNote},
    {32,40,FirstReward::bonusCoins,0,msg::sausageEggFriedRiceTastingNote},
    {42,40,FirstReward::bonusCoins,0,msg::pickledChiliBeefRiceTastingNote},
    {45,40,FirstReward::bonusCoins,0,msg::beefChowFunTastingNote},
    {38,40,FirstReward::bonusCoins,0,msg::jiangxiRiceVermicelliTastingNote},
    {48,40,FirstReward::bonusCoins,0,msg::seafoodRiceVermicelliTastingNote},
    {30,40,FirstReward::bonusCoins,0,msg::nightMarketNoodlesTastingNote},
    {50,40,FirstReward::bonusCoins,0,msg::malaIntestineNoodlesTastingNote},
    {35,40,FirstReward::bonusCoins,0,msg::shanghaiPorkRiceCakesTastingNote},
    {68,0,FirstReward::unlockCosmetic,crabHoodReward,msg::hairyCrabRiceCakesTastingNote},
    {30,40,FirstReward::bonusCoins,0,msg::beijingFriedFlatbreadTastingNote},
    {25,40,FirstReward::bonusCoins,0,msg::eggAndFlatbreadStirFryTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::homestyleRamenTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::homestyleRiceVermicelliTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::homestyleChowFunTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::homestyleRiceCakesTastingNote},
    {15,20,FirstReward::bonusCoins,0,msg::homestyleFriedFlatbreadTastingNote},
    {20,30,FirstReward::bonusCoins,0,msg::mixedBaseStirFryTastingNote},
};
static_assert(std::size(recipeRewards)==recipeCount,"Every normal recipe needs its reward and flavor");
inline constexpr auto spicyDishName=msg::fireBreathingFriedRice;
inline constexpr auto spicyDishFlavor=msg::fireBreathingRiceTastingNote;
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
inline constexpr i18n::Message addOnNames[]={{},msg::lightlyTopped,msg::wellTopped,msg::fullyLoaded,msg::deluxeToppings,msg::mountainOfToppings};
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
inline constexpr i18n::Message heavyRewardNames[]={{},msg::heavyWok,msg::largeHeavyWok,msg::jumboHeavyWok};
