#pragma once
#include "economy.h"
#include <climits>

namespace taste {
constexpr int regionCount=5,slots=7,count=35;
inline constexpr const wchar_t* names[]={L"寻常巷陌",L"川湘赣·嗜辣江湖",L"粤港闽·镬气排档",L"江浙沪·本帮寻鲜",L"京晋陕·酱醋胡同"};
inline constexpr const wchar_t* shortNames[]={L"寻常巷陌",L"川湘赣",L"粤港闽",L"江浙沪",L"京晋陕"};
inline constexpr ItemMask gifts[]={scallionHood,chiliCrown,agedWok,crabCrown,wideSpatula};
inline constexpr const wchar_t* giftNames[]={L"小葱苗头套",L"喷火小红椒头套",L"广式包浆老铁锅",L"螃蟹头套",L"胡同铁板宽锅铲"};
inline constexpr const wchar_t* dishes[count]={
    L"素炒本味",L"葱香家常炒",L"金丝蛋炒",L"清炒时蔬",L"家常炒粉面",L"肉香家常炒",L"满锅什锦炒",
    L"微辣开胃炒",L"红油浓辣炒",L"湘味辣炒蛋",L"呛辣脆时蔬",L"赣派辣嗦粉面",L"川湘爆炒肉",L"魔鬼喷火重锅",
    L"豉油咸香炒",L"浓酱镬气炒",L"豉油滑蛋炒",L"蚝油鲜蔬炒",L"粤式干炒粉面",L"排档海鲜肉炒",L"深夜排档重锅",
    L"猪油蒜香炒",L"油润爆香炒",L"油香嫩蛋炒",L"江南清鲜蔬炒",L"本帮糯香粉糕",L"江南鲜肉蟹炒",L"本帮满载鲜锅",
    L"酱醋咸香炒",L"浓酱老醋炒",L"胡同酱蛋炒",L"酸香脆菜炒",L"铁板胡同饼面",L"京味酱爆肉炒",L"胡同夜市重锅"};
inline constexpr const wchar_t* starterHints[]={L"基础素炒",L"多放葱花",L"加入鸡蛋",L"加入葱花以外素菜",L"使用粉/面/糕/饼",L"加入任意肉/海鲜",L"混炒 / 3种料 / 重锅"};
inline constexpr const wchar_t* flavorHints[]={L"含本区调料",L"本区调料较浓",L"本区调料 + 鸡蛋",L"本区调料 + 任意素菜",L"本区调料 + 粉/面/糕/饼",L"本区调料 + 肉/海鲜",L"本区重锅 / 极浓调料"};
inline constexpr int basicPrices[]={10,12,15,14,16,22,28},flavorPrices[]={14,18,20,18,26,38,48};
inline constexpr int migration[recipeCount]={0,1,2,7,14,3,3,5,1,9,19,3,6,23,12,18,11,19,31,12,25,26,33,30,4,4,4,4,4,6};
inline int regionFor(int ingredient){
    switch(ingredient){
    case scallion:case salt:return 0;
    case chilli:case chiliOil:case pepperPowder:case pickledPepper:return 1;
    case soy:case darkSoy:case oyster:return 2;
    case lard:case garlic:return 3;
    case soybeanPaste:case vinegar:case spice13:return 4;
    default:return -1;
    }
}
inline int giftRegion(ItemMask mask){for(int r=0;r<regionCount;++r)if(mask==gifts[r])return r;return -1;}
inline bool vegetable(int id,bool includeScallion){
    return (includeScallion && id==scallion) || id==cilantro || id==sprouts || id==chineseChive || id==cabbage || id==greens || id==pickledBeans || id==preservedMustard;
}
inline bool meat(int id){return id==sausage || (id>=beef && id<=swimmingCrab) || id==intestine || id==offal;}
inline bool desiredIngredient(int dish,int ingredient){
    const int region=dish/7,slot=dish%7;const bool ticket=regionFor(ingredient)==region;
    if(slot==0 || slot==1 || slot==4 || (slot==6 && region>0))return region==0 && slot==1?ingredient==scallion:ticket;
    if(slot==2)return ingredient==egg || (region>0 && ticket);
    if(slot==3)return vegetable(ingredient,region>0) || (region>0 && ticket);
    if(slot==5)return meat(ingredient) || (region>0 && ticket);
    return regionFor(ingredient)<=0;
}
inline Portions iconAmounts(int dish,const Portions& original){
    auto amounts=original;const int slot=dish%7;std::array<bool,ingredientCount> major{};
    const int peak=*std::max_element(original.begin(),original.end());
    if(peak>0)for(int k=0;k<ingredientCount;++k)if(original[k]>0)amounts[k]=std::max(1,int(1000LL*original[k]/peak));
    long long mainTotal=0,otherTotal=0;
    for(int k=0;k<ingredientCount;++k){
        const bool main=(slot==2 && k==egg) || (slot==3 && vegetable(k,dish/7>0)) || (slot==5 && meat(k)) ||
            ((slot==0 || slot==1 || slot==6) && regionFor(k)==dish/7);
        major[k]=main;if(main && amounts[k]>0)amounts[k]*=3;
        if(main)mainTotal+=amounts[k];else otherTotal+=amounts[k];
    }
    if(mainTotal>0 && otherTotal*2>mainTotal)for(int k=0;k<ingredientCount;++k)if(major[k] && amounts[k]>0)amounts[k]=int((amounts[k]*otherTotal*2+mainTotal-1)/mainTotal);
    return amounts;
}
inline long long total(const Portions& p){return std::accumulate(p.begin(),p.end(),0LL);}
inline std::array<long long,regionCount> amounts(const Portions& p){
    std::array<long long,regionCount> out{};
    for(int i=0;i<ingredientCount;++i){int r=regionFor(i);if(r>=0)out[r]+=p[i];}return out;
}
inline int completed(const std::array<int,count>& records,int region){
    int n=0;for(int s=0;s<slots;++s)n+=records[region*slots+s]>0;return n;
}
inline unsigned matches(int region,const Portions& p,unsigned staples,bool heavy){
    const auto a=amounts(p);const long long all=total(p),r=a[region];
    bool veg=false,protein=false;int kinds=0;
    for(int i=0;i<ingredientCount;++i)if(p[i]>0){veg|=vegetable(i,region!=0);protein|=meat(i);++kinds;}
    const bool nonRice=(staples&allStaples&~stapleBit(rice))!=0;
    bool conditions[slots]{};
    if(region==0){
        conditions[0]=true;conditions[1]=p[scallion]>=12 || (all>0 && 100LL*p[scallion]>=all*35);
        conditions[2]=p[egg]>0;conditions[3]=veg;conditions[4]=nonRice;conditions[5]=protein;
        conditions[6]=stapleNumber(staples)>1 || kinds>=3 || heavy;
    }else{
        conditions[0]=r>=1;conditions[1]=r>=14 || (all>0 && r*100>=all*35);
        conditions[2]=r>=1 && p[egg]>0;conditions[3]=r>=1 && veg;
        conditions[4]=r>=1 && nonRice;conditions[5]=r>=1 && protein;
        conditions[6]=(heavy && r>=15) || (r>=24 && r*100>=all*70);
    }
    unsigned bits=0;for(int s=0;s<slots;++s)if(conditions[s])bits|=1u<<s;return bits;
}
inline int pickSlot(int region,unsigned bits,const std::array<int,count>& records){
    for(bool missing:{true,false})for(int s=slots-1;s>=0;--s)
        if((bits&(1u<<s)) && (!missing || records[region*slots+s]==0))return region*slots+s;
    return region*slots;
}
inline int choose(const Portions& p,unsigned staples,bool heavy,int focused,const std::array<int,count>& records,int preferred=-1){
    const auto a=amounts(p);const auto strong=a[1]+a[2]+a[3]+a[4],all=total(p);
    std::array<bool,regionCount> candidates{};candidates[0]=strong==0 || strong*100<all*15;
    for(int r=1;r<regionCount;++r)candidates[r]=a[r]>0;
    if(preferred>=0 && preferred<count && candidates[preferred/7] && (matches(preferred/7,p,staples,heavy)&(1u<<(preferred%7))))return preferred;
    if(focused>=0 && focused<regionCount && candidates[focused])return pickSlot(focused,matches(focused,p,staples,heavy),records);
    int best=-1;bool bestNew=false;
    // Flavor regions precede the starter region on equal amounts.
    for(int r:{1,2,3,4,0})if(candidates[r]){
        const auto bits=matches(r,p,staples,heavy);const int slot=pickSlot(r,bits,records);
        const bool fresh=records[slot]==0;
        if(best<0 || (fresh && !bestNew) || (fresh==bestNew && a[r]>a[best])){best=r;bestNew=fresh;}
    }
    if(best<0)best=0;
    return pickSlot(best,matches(best,p,staples,heavy),records);
}
inline int base(int id){return id<slots?basicPrices[id%slots]:flavorPrices[id%slots];}
inline int bonus(int id){return id<slots?(id%slots<5?15:25):(id%slots<5?20:35);}
}
