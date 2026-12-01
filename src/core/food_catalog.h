#pragma once
#include "core/messages.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <numeric>
#include <string>

enum Ingredient {scallion,egg,salt,chilli,soy,cilantro,sprouts,sausage,
    soybeanPaste,spice13,vinegar,darkSoy,garlic,chiliOil,pickledPepper,pepperPowder,oyster,lard,
    chineseChive,cabbage,greens,beef,pork,belly,sausageDice,ham,shrimp,hairyCrab,swimmingCrab,
    pickledBeans,preservedMustard,intestine,offal,ingredientCount};
using Portions=std::array<int,ingredientCount>;
using ItemMask=std::uint64_t;
enum Staple {rice,instantNoodles,riceNoodles,wideNoodles,riceCake,pancake,stapleCount};
enum class StapleMode {ordered,random,mixed};
inline constexpr i18n::Message stapleNames[]={msg::rice,msg::instantNoodles,msg::riceVermicelli,msg::wideRiceNoodles,msg::slicedRiceCakes,msg::flatbread};
inline constexpr i18n::Message stapleDescriptions[]={
    msg::riceDescription,msg::instantNoodlesDescription,
    msg::riceVermicelliDescription,msg::wideRiceNoodlesDescription,
    msg::slicedRiceCakesDescription,msg::flatbreadDescription};
constexpr unsigned stapleBit(int id){return 1u<<id;}
constexpr unsigned allStaples=(1u<<stapleCount)-1;
inline int stapleNumber(unsigned mask){int n=0;for(int i=0;i<stapleCount;++i)n+=(mask>>i)&1;return n;}
inline int singleStaple(unsigned mask){for(int i=0;i<stapleCount;++i)if(mask==stapleBit(i))return i;return -1;}
struct StaplePart {int kind,ordinal;};
inline StaplePart staplePart(unsigned mask,int index){
    mask&=allStaples;if(!mask)mask=1;
    const int n=stapleNumber(mask);int slot=index%n;
    for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i)){if(slot--==0)return {i,index/n};}
    return {rice,index};
}
inline bool stapleVisible(StaplePart p){
    constexpr int stride[]={1,3,6,8,7,4};return p.ordinal%stride[p.kind]==0;
}
inline std::wstring stapleText(unsigned mask){
    std::wstring text;
    for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i)){if(!text.empty())text+=msg::stapleSeparator.wide();text+=stapleNames[i];}
    return text;
}
enum class Shelf {ingredients,hats,pans,spatulas,cats};
struct Decoration {i18n::Message name;int price;ItemMask mask;Shelf shelf;i18n::Message description;};
constexpr ItemMask ingredientBit(int id){return ItemMask(1)<<(id<8?id+4:id+9);}
constexpr ItemMask creamWok=1,orangeCat=8,pumpkinHat=ItemMask(1)<<12,retiredFrogHat=ItemMask(1)<<13,
    woodSpatula=ItemMask(1)<<14,fishHood=ItemMask(1)<<15,recoveryCone=ItemMask(1)<<16;
constexpr ItemMask scallionHood=ItemMask(1)<<42,chiliCrown=ItemMask(1)<<43,agedWok=ItemMask(1)<<44,
    crabCrown=ItemMask(1)<<45,wideSpatula=ItemMask(1)<<46;
inline bool isPowder(int id){return id==salt || id==spice13 || id==pepperPowder;}
inline bool isWet(int id){return id==soy || id==vinegar || id==darkSoy || id==chiliOil || id==oyster || id==soybeanPaste || id==lard;}
inline bool needsSpoon(int id){return isWet(id);}
inline bool isSeasoning(int id){return id==scallion || id==salt || id==chilli || id==soy || (id>=soybeanPaste && id<=lard);}
inline int ingredientGroup(int id){
    if(id==chineseChive || id==cabbage || id==greens || id==egg || id==cilantro || id==sprouts)return 0;
    if((id>=beef && id<=swimmingCrab) || id==sausage)return 1;
    return 2;
}
inline constexpr unsigned ingredientColors[]={
    0x9DB981,0xEBC470,0xE5E6D9,0xC9785C,0x70452D,0x8CA774,0xE6D5A3,0xBD7969,
    0x865A2D,0xB5A184,0x44261E,0x30201A,0xE9DEB0,0xD46727,0xD8CF9A,0x958063,0x5D3720,0xEEE9D7,
    0xCFD38D,0xAED18E,0x558661,0x965F49,0xC28B76,0xC58C78,0xAC5449,0xD88E86,
    0xE3B6A0,0xD37B47,0xDB8C55,0x7A8855,0xAF9258,0xB88C66,0x8B6350
};
inline constexpr Decoration catalog[]={
    {msg::scallions,0,ingredientBit(scallion),Shelf::ingredients,msg::scallionsDescription},
    {msg::egg,20,ingredientBit(egg),Shelf::ingredients,msg::eggDescription},
    {msg::salt,10,ingredientBit(salt),Shelf::ingredients,msg::saltDescription},
    {msg::birdsEyeChilies,30,ingredientBit(chilli),Shelf::ingredients,msg::birdsEyeChiliesDescription},
    {msg::lightSoySauce,40,ingredientBit(soy),Shelf::ingredients,msg::lightSoySauceDescription},
    {msg::cilantro,20,ingredientBit(cilantro),Shelf::ingredients,msg::cilantroDescription},
    {msg::soybeanSprouts,30,ingredientBit(sprouts),Shelf::ingredients,msg::soybeanSproutsDescription},
    {msg::chineseSausageSlices,50,ingredientBit(sausage),Shelf::ingredients,msg::chineseSausageSlicesDescription},
    {msg::soybeanPaste,55,ingredientBit(soybeanPaste),Shelf::ingredients,msg::soybeanPasteDescription},
    {msg::thirteenSpiceBlend,45,ingredientBit(spice13),Shelf::ingredients,msg::thirteenSpiceBlendDescription},
    {msg::agedBlackVinegar,45,ingredientBit(vinegar),Shelf::ingredients,msg::agedBlackVinegarDescription},
    {msg::darkSoySauce,55,ingredientBit(darkSoy),Shelf::ingredients,msg::darkSoySauceDescription},
    {msg::mincedGarlic,30,ingredientBit(garlic),Shelf::ingredients,msg::mincedGarlicDescription},
    {msg::chiliOil,65,ingredientBit(chiliOil),Shelf::ingredients,msg::chiliOilDescription},
    {msg::pickledChilies,55,ingredientBit(pickledPepper),Shelf::ingredients,msg::pickledChiliesDescription},
    {msg::groundSichuanPepper,50,ingredientBit(pepperPowder),Shelf::ingredients,msg::groundSichuanPepperDescription},
    {msg::oysterSauce,60,ingredientBit(oyster),Shelf::ingredients,msg::oysterSauceDescription},
    {msg::lard,60,ingredientBit(lard),Shelf::ingredients,msg::lardDescription},
    {msg::yellowChives,35,ingredientBit(chineseChive),Shelf::ingredients,msg::yellowChivesDescription},
    {msg::shreddedCabbage,30,ingredientBit(cabbage),Shelf::ingredients,msg::shreddedCabbageDescription},
    {msg::choppedGreens,30,ingredientBit(greens),Shelf::ingredients,msg::choppedGreensDescription},
    {msg::slicedBeef,95,ingredientBit(beef),Shelf::ingredients,msg::slicedBeefDescription},
    {msg::shreddedPork,65,ingredientBit(pork),Shelf::ingredients,msg::shreddedPorkDescription},
    {msg::slicedPorkBelly,75,ingredientBit(belly),Shelf::ingredients,msg::slicedPorkBellyDescription},
    {msg::dicedChineseSausage,55,ingredientBit(sausageDice),Shelf::ingredients,msg::dicedChineseSausageDescription},
    {msg::dicedHam,45,ingredientBit(ham),Shelf::ingredients,msg::dicedHamDescription},
    {msg::shrimp,100,ingredientBit(shrimp),Shelf::ingredients,msg::shrimpDescription},
    {msg::hairyCrabPieces,150,ingredientBit(hairyCrab),Shelf::ingredients,msg::hairyCrabPiecesDescription},
    {msg::swimmingCrabPieces,150,ingredientBit(swimmingCrab),Shelf::ingredients,msg::swimmingCrabPiecesDescription},
    {msg::pickledLongBeans,45,ingredientBit(pickledBeans),Shelf::ingredients,msg::pickledLongBeansDescription},
    {msg::pickledMustardStem,40,ingredientBit(preservedMustard),Shelf::ingredients,msg::pickledMustardStemDescription},
    {msg::porkIntestines,100,ingredientBit(intestine),Shelf::ingredients,msg::porkIntestinesDescription},
    {msg::beefOffal,110,ingredientBit(offal),Shelf::ingredients,msg::beefOffalDescription},
    {msg::pumpkinHood,180,pumpkinHat,Shelf::hats,msg::pumpkinHoodDescription},
    {msg::yellowCroakerHood,220,fishHood,Shelf::hats,msg::yellowCroakerHoodDescription},
    {msg::recoveryCone,180,recoveryCone,Shelf::hats,msg::recoveryConeDescription},
    {msg::creamColoredWok,150,creamWok,Shelf::pans,msg::creamColoredWokDescription},
    {msg::beechwoodSpatula,100,woodSpatula,Shelf::spatulas,msg::beechwoodSpatulaDescription},
    {msg::orangeAndWhiteCat,420,orangeCat,Shelf::cats,msg::orangeAndWhiteCatDescription},
    {msg::scallionSproutHood,0,scallionHood,Shelf::hats,msg::scallionSproutHoodDescription},
    {msg::firecrackerChiliHood,0,chiliCrown,Shelf::hats,msg::firecrackerChiliHoodDescription},
    {msg::seasonedCantoneseWok,0,agedWok,Shelf::pans,msg::seasonedCantoneseWokDescription},
    {msg::crabHood,0,crabCrown,Shelf::hats,msg::crabHoodDescription},
    {msg::wideHutongSpatula,0,wideSpatula,Shelf::spatulas,msg::wideHutongSpatulaDescription}
};
struct Recipe {
    i18n::Message name;i18n::Message hint;int main,second;
    int staple=rice;
    std::array<int,6> essential{{-1,-1,-1,-1,-1,-1}};
};
inline constexpr Recipe recipes[]={
    {msg::plainFriedRice,msg::plainFriedRiceHint,-1,-1},
    {msg::scallionFriedRice,msg::scallionFriedRiceHint,scallion,-1},
    {msg::goldenEggFriedRice,msg::goldenEggFriedRiceHint,egg,-1},
    {msg::birdsEyeChiliFriedRice,msg::birdsEyeChiliFriedRiceHint,chilli,-1},
    {msg::soySauceFriedRice,msg::soySauceFriedRiceHint,soy,-1},
    {msg::cilantroFriedRice,msg::cilantroFriedRiceHint,cilantro,-1},
    {msg::beanSproutFriedRice,msg::beanSproutFriedRiceHint,sprouts,-1},
    {msg::lapCheongFriedRice,msg::lapCheongFriedRiceHint,sausage,-1},
    {msg::scallionAndEggFriedRice,msg::scallionAndEggFriedRiceHint,egg,scallion},
    {msg::chiliAndEggFriedRice,msg::chiliAndEggFriedRiceHint,egg,chilli},
    {msg::soyGlazedSausageRice,msg::soyGlazedSausageRiceHint,sausage,soy},
    {msg::cilantroSproutRice,msg::cilantroSproutRiceHint,sprouts,cilantro},
    {msg::houseSpecialFriedRice,msg::houseSpecialFriedRiceHint,-1,-1},
    {msg::sausageEggFriedRice,msg::sausageEggFriedRiceHint,sausageDice,egg,rice,{egg,sausageDice,scallion,lard,garlic,-1}},
    {msg::pickledChiliBeefRice,msg::pickledChiliBeefRiceHint,beef,pickledBeans,rice,{beef,pickledBeans,egg,pickledPepper,darkSoy,-1}},
    {msg::beefChowFun,msg::beefChowFunHint,beef,sprouts,wideNoodles,{beef,sprouts,chineseChive,darkSoy,oyster,-1}},
    {msg::jiangxiRiceVermicelli,msg::jiangxiRiceVermicelliHint,pork,sprouts,riceNoodles,{pork,sprouts,egg,chiliOil,spice13,darkSoy}},
    {msg::seafoodRiceVermicelli,msg::seafoodRiceVermicelliHint,shrimp,egg,riceNoodles,{shrimp,egg,greens,oyster,garlic,-1}},
    {msg::nightMarketNoodles,msg::nightMarketNoodlesHint,egg,ham,instantNoodles,{egg,ham,greens,oyster,spice13,chiliOil}},
    {msg::malaIntestineNoodles,msg::malaIntestineNoodlesHint,intestine,pickledBeans,instantNoodles,{intestine,pickledBeans,pickledPepper,pepperPowder,darkSoy,-1}},
    {msg::shanghaiPorkRiceCakes,msg::shanghaiPorkRiceCakesHint,pork,greens,riceCake,{pork,greens,lard,oyster,-1,-1}},
    {msg::hairyCrabRiceCakes,msg::hairyCrabRiceCakesHint,hairyCrab,scallion,riceCake,{hairyCrab,scallion,lard,darkSoy,garlic,-1}},
    {msg::beijingFriedFlatbread,msg::beijingFriedFlatbreadHint,pork,cabbage,pancake,{pork,cabbage,sprouts,soybeanPaste,vinegar,garlic}},
    {msg::eggAndFlatbreadStirFry,msg::eggAndFlatbreadStirFryHint,egg,chineseChive,pancake,{egg,chineseChive,spice13,vinegar,-1,-1}},
    {msg::homestyleRamen,msg::homestyleRamenHint,-1,-1,instantNoodles},
    {msg::homestyleRiceVermicelli,msg::homestyleRiceVermicelliHint,-1,-1,riceNoodles},
    {msg::homestyleChowFun,msg::homestyleChowFunHint,-1,-1,wideNoodles},
    {msg::homestyleRiceCakes,msg::homestyleRiceCakesHint,-1,-1,riceCake},
    {msg::homestyleFriedFlatbread,msg::homestyleFriedFlatbreadHint,-1,-1,pancake},
    {msg::mixedBaseStirFry,msg::mixedBaseStirFryHint,-1,-1,-1}
};
constexpr int recipeCount=int(std::size(recipes));
inline long long recipeAmount(const Portions& p,int id){
    if(id<0)return 0;
    long long n=p[id];
    if(id==sausageDice)n+=p[sausage];
    if(id==hairyCrab)n+=p[swimmingCrab];
    if(id==chineseChive)n+=p[scallion];
    return n;
}
inline Portions recipeSample(int id){
    Portions p{};const auto& r=recipes[id];
    if(id>=13 && id<=23){
        for(int k:r.essential)if(k>=0)p[k]=isSeasoning(k)?2:6;
    }else{
        if(r.main>=0)p[r.main]=8;
        if(r.second>=0)p[r.second]=4;
        if(id==12){p[egg]=5;p[sausage]=4;p[scallion]=3;}
    }
    return p;
}
inline unsigned recipeStaples(int id){return recipes[id].staple<0?stapleBit(rice)|stapleBit(instantNoodles):stapleBit(recipes[id].staple);}
inline int dishFor(Portions p,unsigned stapleMask=1){
    const int primary=singleStaple(stapleMask);
    if(primary<0)return recipeCount-1;
    long long foods=0;for(int k=0;k<ingredientCount;++k)if(!isSeasoning(k))foods+=p[k];
    int best=-1;long long score=-1;
    for(int i=13;i<=23;++i){
        const auto& r=recipes[i];if(r.staple!=primary)continue;
        bool matches=true;long long value=0;
        for(int k:r.essential)if(k>=0){const auto n=recipeAmount(p,k);matches&=n>0;value+=std::min(20LL,n);}
        matches&=recipeAmount(p,r.main)*100>=std::max(1LL,foods)*18;
        if(matches && value>score){best=i;score=value;}
    }
    if(best>=0)return best;
    if(primary!=rice)return 23+primary;
    p[salt]=0;long long total=std::accumulate(p.begin(),p.end(),0LL);
    if(!total)return 0;
    const int first=int(std::max_element(p.begin(),p.end())-p.begin()),most=p[first];p[first]=0;
    const int second=int(std::max_element(p.begin(),p.end())-p.begin());
    if(first>=8 || most*100LL<total*40)return 12;
    for(int i=1;i<12;++i)if(recipes[i].main==first && recipes[i].second==second && p[second]*100LL>=total*18)return i;
    for(int i=1;i<12;++i)if(recipes[i].main==first && recipes[i].second==-1)return i;
    return 12;
}
inline std::wstring dishTitle(int id,unsigned mask){
    if(stapleNumber(mask)!=2 || id!=recipeCount-1)return recipes[id].name.wide();
    constexpr i18n::Message shortNames[]={msg::shortRice,msg::noodles,msg::riceVermicelli,msg::shortRiceNoodles,msg::riceCakes,msg::flatbreadStrips};
    int selected[2]{}, n=0;
    for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i))selected[n++]=i;
    return msg::twoBaseDish.format(shortNames[selected[0]],shortNames[selected[1]]);
}
inline bool recipeUses(int recipe,int ingredient){
    if(recipe<0 || recipe>=recipeCount)return false;
    const auto& r=recipes[recipe];
    if(ingredient==sausage && (r.main==sausageDice || r.second==sausageDice))return true;
    if(ingredient==swimmingCrab && r.main==hairyCrab)return true;
    if(ingredient==scallion && r.second==chineseChive)return true;
    return ingredient==r.main || ingredient==r.second || std::find(r.essential.begin(),r.essential.end(),ingredient)!=r.essential.end();
}
inline bool recipeMainUses(int recipe,int ingredient){
    if(recipe<0 || recipe>=recipeCount)return false;
    const int main=recipes[recipe].main;
    return ingredient==main || (main==sausageDice && ingredient==sausage) ||
           (main==hairyCrab && ingredient==swimmingCrab);
}
inline std::wstring portionText(const Portions& p){
    std::wstring text;
    for(int i=0;i<ingredientCount;++i)if(p[i]){if(!text.empty())text+=msg::portionSeparator.wide();text+=msg::ingredientPortions.format(catalog[i].name,p[i]);}
    return text.empty()?msg::noToppings.wide():text;
}
