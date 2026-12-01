#pragma once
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
inline constexpr const wchar_t* stapleNames[]={L"米饭",L"泡面面饼",L"米粉",L"宽河粉",L"年糕片",L"烙饼"};
inline constexpr const wchar_t* stapleDescriptions[]={
    L"饱满米粒，颗粒分明。",L"卷曲面条直接入锅，颠起时根根可见。",
    L"细白米粉，柔软成束。",L"宽扁河粉，折叠的粉带裹着酱汁。",
    L"奶白色椭圆年糕片，切面厚实。",L"切好的金黄饼丝，带着焦香边。"};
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
    for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i)){if(!text.empty())text+=L"＋";text+=stapleNames[i];}
    return text;
}
enum class Shelf {ingredients,hats,pans,spatulas,cats};
struct Decoration {const wchar_t* name;int price;ItemMask mask;Shelf shelf;const wchar_t* description;};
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
    {L"葱花",0,ingredientBit(scallion),Shelf::ingredients,L"翠绿葱圈，落锅和料盒中保持相同大小。"},
    {L"鸡蛋",20,ingredientBit(egg),Shelf::ingredients,L"金黄炒蛋碎块，适合搭配各种主食。"},
    {L"盐",10,ingredientBit(salt),Shelf::ingredients,L"细小盐晶，撒落后逐渐融入主食。"},
    {L"小米辣",30,ingredientBit(chilli),Shelf::ingredients,L"完整红椒带着绿蒂，翻炒时清晰可见。"},
    {L"生抽",40,ingredientBit(soy),Shelf::ingredients,L"小勺舀取，聚成酱滴，翻炒后染上浅酱色。"},
    {L"香菜",20,ingredientBit(cilantro),Shelf::ingredients,L"带短梗的绿叶，形状与葱花不同。"},
    {L"黄豆芽",30,ingredientBit(sprouts),Shelf::ingredients,L"黄豆头拖着弯弯的白芽。"},
    {L"腊肠片",50,ingredientBit(sausage),Shelf::ingredients,L"斜切薄片，切面里看得见肥丁。"},
    {L"黄豆酱",55,ingredientBit(soybeanPaste),Shelf::ingredients,L"油润的棕褐色稠酱，夹着半颗黄豆，成团落锅。"},
    {L"十三香",45,ingredientBit(spice13),Shelf::ingredients,L"浅灰褐细粉，夹着细小深色香料末。"},
    {L"老陈醋",45,ingredientBit(vinegar),Shelf::ingredients,L"深琥珀褐色液体，勺边留着醋色挂壁。"},
    {L"老抽",55,ingredientBit(darkSoy),Shelf::ingredients,L"乌黑浓稠的酱汁，着色比生抽更明显。"},
    {L"蒜末",30,ingredientBit(garlic),Shelf::ingredients,L"乳白微黄的湿润碎粒，大小不一。"},
    {L"辣椒油",65,ingredientBit(chiliOil),Shelf::ingredients,L"橙红清油裹着辣椒碎、椒籽和少量芝麻。"},
    {L"泡椒",55,ingredientBit(pickledPepper),Shelf::ingredients,L"红绿小椒泡在淡黄色汁水中，切口露着椒籽。"},
    {L"花椒面",50,ingredientBit(pepperPowder),Shelf::ingredients,L"灰棕色粗粉，能看见深褐色花椒壳碎末。"},
    {L"蚝油",60,ingredientBit(oyster),Shelf::ingredients,L"油亮的深棕膏状酱汁，流动缓慢、质地细腻。"},
    {L"猪油",60,ingredientBit(lard),Shelf::ingredients,L"乳白凝固油膏，受热逐渐化成淡黄透明油脂。"},
    {L"韭黄",35,ingredientBit(chineseChive),Shelf::ingredients,L"细长的嫩黄色韭黄段，夹着一点浅绿。"},
    {L"包菜丝",30,ingredientBit(cabbage),Shelf::ingredients,L"浅绿卷曲叶丝，搭配炒面和炒饼。"},
    {L"青菜段",30,ingredientBit(greens),Shelf::ingredients,L"深绿叶片和浅色短菜梗。"},
    {L"牛肉片",95,ingredientBit(beef),Shelf::ingredients,L"深褐肉片带着浅色纹理，适合干炒牛河。"},
    {L"猪肉丝",65,ingredientBit(pork),Shelf::ingredients,L"粉褐色细肉丝，翻炒时与粉面缠在一起。"},
    {L"五花肉片",75,ingredientBit(belly),Shelf::ingredients,L"肉色与奶白肥肉相间的薄片。"},
    {L"腊肠粒",55,ingredientBit(sausageDice),Shelf::ingredients,L"暗红小方粒，点着白色肥丁。"},
    {L"火腿丁",45,ingredientBit(ham),Shelf::ingredients,L"粉红色小方丁，边缘略深。"},
    {L"虾仁",100,ingredientBit(shrimp),Shelf::ingredients,L"粉白卷曲虾仁，带着浅橙色节纹。"},
    {L"毛蟹块",150,ingredientBit(hairyCrab),Shelf::ingredients,L"橙红小蟹壳，切口露出白色蟹肉。"},
    {L"梭子蟹块",150,ingredientBit(swimmingCrab),Shelf::ingredients,L"带尖角的橙红蟹壳和奶白蟹肉。"},
    {L"酸豆角",45,ingredientBit(pickledBeans),Shelf::ingredients,L"深橄榄绿小段，切面能看见圆孔。"},
    {L"榨菜碎",40,ingredientBit(preservedMustard),Shelf::ingredients,L"黄褐色不规则小碎块。"},
    {L"肥肠",100,ingredientBit(intestine),Shelf::ingredients,L"棕褐色卷曲管段，切口带着浅色内圈。"},
    {L"牛杂",110,ingredientBit(offal),Shelf::ingredients,L"深浅褐色的不规则块，表面有细纹。"},
    {L"南瓜头套",180,pumpkinHat,Shelf::hats,L"橘色小南瓜，瓜瓣中央留着一截绿梗。"},
    {L"黄鱼头套",220,fishHood,Shelf::hats,L"小黄鱼横着抱住猫头，耳朵露在外面。"},
    {L"伊丽莎白圈",180,recoveryCone,Shelf::hats,L"奶白色半透明小喇叭。"},
    {L"奶油色炒锅",150,creamWok,Shelf::pans,L"暖奶油色的深炒锅。"},
    {L"榉木锅铲",100,woodSpatula,Shelf::spatulas,L"宽铲面带着浅浅木纹。"},
    {L"橘白猫",420,orangeCat,Shelf::cats,L"橘色毛皮和奶白色爪子。"},
    {L"小葱苗头套",0,scallionHood,Shelf::hats,L"寻常巷陌图鉴 100% 领取，嫩绿葱芽露出双耳。"},
    {L"喷火小红椒头套",0,chiliCrown,Shelf::hats,L"川湘赣图鉴 100% 领取，弯弯红椒带着绿蒂。"},
    {L"广式包浆老铁锅",0,agedWok,Shelf::pans,L"粤港闽图鉴 100% 领取；三阶容量，无加料上限。"},
    {L"螃蟹头套",0,crabCrown,Shelf::hats,L"江浙沪图鉴 100% 领取，小蟹钳露在双耳之间。"},
    {L"胡同铁板宽锅铲",0,wideSpatula,Shelf::spatulas,L"京晋陕图鉴 100% 领取；三阶镬气与重锅省力。"}
};
struct Recipe {
    const wchar_t* name;const wchar_t* hint;int main,second;
    int staple=rice;
    std::array<int,6> essential{{-1,-1,-1,-1,-1,-1}};
};
inline constexpr Recipe recipes[]={
    {L"素炒饭",L"只颠主食，或撒一点盐。",-1,-1},
    {L"葱花炒饭",L"让葱香盖过其他味道。",scallion,-1},
    {L"金丝蛋炒饭",L"鸡蛋占大头，保留金黄的颜色。",egg,-1},
    {L"小米辣炒饭",L"让整颗红椒唱主角。",chilli,-1},
    {L"酱油炒饭",L"用小勺多舀些生抽。",soy,-1},
    {L"香菜炒饭",L"最爱带梗的绿叶。",cilantro,-1},
    {L"银芽炒饭",L"多放些黄头白身的豆芽。",sprouts,-1},
    {L"腊味炒饭",L"让腊肠成为锅里的主料。",sausage,-1},
    {L"葱香蛋丝炒饭",L"鸡蛋最多，再配足量葱花。",egg,scallion},
    {L"小米辣蛋丝炒饭",L"鸡蛋最多，小米辣排第二。",egg,chilli},
    {L"豉油腊味炒饭",L"腊肠最多，用足量生抽调味。",sausage,soy},
    {L"香菜银芽炒饭",L"豆芽最多，香菜次之。",sprouts,cilantro},
    {L"什锦炒饭",L"至少三种主料，分量比较均衡。",-1,-1},
    {L"猪油腊肠蛋炒饭",L"鸡蛋、腊肠、葱花，配猪油和蒜末。",sausageDice,egg,rice,{egg,sausageDice,scallion,lard,garlic,-1}},
    {L"泡椒牛肉炒饭",L"牛肉、酸豆角、鸡蛋，配泡椒和老抽。",beef,pickledBeans,rice,{beef,pickledBeans,egg,pickledPepper,darkSoy,-1}},
    {L"干炒牛河",L"牛肉、豆芽、韭黄，配老抽和蚝油。",beef,sprouts,wideNoodles,{beef,sprouts,chineseChive,darkSoy,oyster,-1}},
    {L"江西爆炒米粉",L"肉丝、豆芽、鸡蛋，配辣椒油、十三香和老抽。",pork,sprouts,riceNoodles,{pork,sprouts,egg,chiliOil,spice13,darkSoy}},
    {L"海鲜炒米粉",L"虾仁、鸡蛋、青菜，配蚝油和蒜末。",shrimp,egg,riceNoodles,{shrimp,egg,greens,oyster,garlic,-1}},
    {L"夜市铁板炒泡面",L"鸡蛋、火腿、青菜，配蚝油、十三香和辣椒油。",egg,ham,instantNoodles,{egg,ham,greens,oyster,spice13,chiliOil}},
    {L"麻辣肥肠炒面",L"肥肠、酸豆角，配泡椒、花椒面和老抽。",intestine,pickledBeans,instantNoodles,{intestine,pickledBeans,pickledPepper,pepperPowder,darkSoy,-1}},
    {L"本帮肉丝炒年糕",L"肉丝和青菜，配猪油与蚝油。",pork,greens,riceCake,{pork,greens,lard,oyster,-1,-1}},
    {L"毛蟹炒年糕",L"蟹块与葱花，配猪油、老抽和蒜末。",hairyCrab,scallion,riceCake,{hairyCrab,scallion,lard,darkSoy,garlic,-1}},
    {L"京味酱香炒饼",L"肉丝、包菜、豆芽，配黄豆酱、老陈醋和蒜末。",pork,cabbage,pancake,{pork,cabbage,sprouts,soybeanPaste,vinegar,garlic}},
    {L"家常蛋炒饼",L"鸡蛋与韭黄或葱花，配十三香和老陈醋。",egg,chineseChive,pancake,{egg,chineseChive,spice13,vinegar,-1,-1}},
    {L"家常炒泡面",L"卷曲泡面搭配自己喜欢的料。",-1,-1,instantNoodles},
    {L"家常炒米粉",L"细白米粉搭配自己喜欢的料。",-1,-1,riceNoodles},
    {L"家常炒河粉",L"宽扁河粉搭配自己喜欢的料。",-1,-1,wideNoodles},
    {L"家常炒年糕",L"软糯年糕搭配自己喜欢的料。",-1,-1,riceCake},
    {L"家常炒饼",L"金黄饼丝搭配自己喜欢的料。",-1,-1,pancake},
    {L"什锦混合炒",L"勾选两种或更多主食，选择混合炒。",-1,-1,-1}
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
    if(stapleNumber(mask)!=2 || id!=recipeCount-1)return recipes[id].name;
    constexpr const wchar_t* shortNames[]={L"饭",L"面",L"米粉",L"河粉",L"年糕",L"饼丝"};
    std::wstring s;for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i))s+=shortNames[i];
    return s+L"双拼";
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
    for(int i=0;i<ingredientCount;++i)if(p[i]){if(!text.empty())text+=L"  ·  ";text+=catalog[i].name;text+=L" "+std::to_wstring(p[i])+L" 份";}
    return text.empty()?L"未加料":text;
}
