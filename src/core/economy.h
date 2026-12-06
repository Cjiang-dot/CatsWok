#pragma once
#include "core/messages.h"
#include "food_catalog.h"

struct ServingReward {
    int base=0,bonus=0,heavy=0,tier=0,extras=0,amountTier=0;
    int aroma=0,region=-1,slot=-1;
    unsigned completedRegions=0;
    std::int64_t total() const{return std::int64_t(base)+extras+bonus+heavy+aroma;}
};
struct AddOnFee {
    int volume=0,quality=0,tier=0;
    int total() const{return std::min(30,volume+quality);}
};
inline constexpr i18n::Message addOnNames[]={{},msg::lightlyTopped,msg::wellTopped,msg::fullyLoaded,msg::deluxeToppings,msg::mountainOfToppings};
inline AddOnFee addOnFee(const PortionBag& p){
    const long long amount=std::accumulate(p.begin(),p.end(),0LL);
    const int tier=amount==0?0:(amount<24?1:(amount<48?2:(amount<96?3:(amount<144?4:5))));
    constexpr int volumeFees[]={0,2,4,7,11,15};
    int basic=0,premium=0;
    for(int k=0;k<ingredientCount();++k)if(p[k]>0){
        const int price=ingredient(k).price;
        if(price==150)premium+=6;
        else if(price>=95 && price<=110)premium+=3;
        else if(price>=10 && price<=75)++basic;
    }
    return {volumeFees[tier],std::min(15,std::min(5,basic/2)+premium),tier};
}
inline int heavyRewardTier(int milliseconds){return milliseconds<=0?0:(milliseconds<3000?1:(milliseconds<4500?2:3));}
inline constexpr int heavyRewardCoins[]={0,8,15,25};
inline constexpr i18n::Message heavyRewardNames[]={{},msg::heavyWok,msg::largeHeavyWok,msg::jumboHeavyWok};
