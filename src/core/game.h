#pragma once
#include <climits>
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <string>
#include <random>
#include "regions.h"
#include "input_settings.h"

struct Game {
    static constexpr int batchSize=100,minimumTosses=3;
    enum class Action {key,toss,heavyToss};
    explicit Game(std::filesystem::path path, bool loadExisting = true);
    bool displayed(int id) const{return id>=0 && id<ingredientCount && (equipped&ingredientBit(id));}
    int panTier() const{return owned&agedWok?3:(owned&creamWok?2:1);}
    int spatulaTier() const{return owned&wideSpatula?3:(owned&woodSpatula?2:1);}
    int capacity() const{return panTier()==1?48:(panTier()==2?108:INT_MAX);}
    bool full() const{return taste::total(portions)>=capacity();}
    int regionDone(int r) const{return taste::completed(regionServings,r);}
    bool regionDisplayed(int r) const{if(r==0)return true;for(int i=0;i<ingredientCount;++i)if(taste::regionFor(i)==r && displayed(i))return true;return false;}
    bool ownsRegionIngredient(int r) const{for(int i=0;i<ingredientCount;++i)if(taste::regionFor(i)==r && (owned&ingredientBit(i)))return true;return false;}
    bool claimRegion(int r){
        if(r<0 || r>=5 || regionDone(r)!=7 || (claimedRegionRewards&(1u<<r)))return false;
        claimedRegionRewards|=1u<<r;owned|=taste::gifts[r];dirty=true;return true;
    }
    void focusRegion(int r){focusedRegion=focusedRegion==r?-1:r;preferredSlot=-1;favorite=-1;remaining=0;dirty=true;}
    void preferDish(int id){
        if(id<0 || id>=taste::count)return;
        if(preferredSlot==id){preferredSlot=-1;focusedRegion=-1;}
        else{preferredSlot=id;focusedRegion=id/7;favorite=-1;}
        remaining=0;dirty=true;
    }
    void setBiasChance(int chance){biasChance=biasRates[biasIndex(chance)];remaining=0;dirty=true;}
    void clearBias(){favorite=preferredSlot=focusedRegion=-1;remaining=0;dirty=true;}
    std::array<bool,ingredientCount> biasPool() const {
        std::array<bool,ingredientCount> pool{};
        for(int i=0;i<ingredientCount;++i)if(displayed(i)){
            if(preferredSlot>=0)pool[i]=taste::desiredIngredient(preferredSlot,i);
            else if(favorite>=0)pool[i]=i==favorite;
            else if(focusedRegion>=0){const int r=focusedRegion,at=r*7;
                pool[i]=taste::regionFor(i)==r || (!regionServings[at+2] && i==egg) ||
                    (!regionServings[at+3] && taste::vegetable(i,r!=0)) || (!regionServings[at+5] && taste::meat(i));
            }
        }
        return pool;
    }
    bool biasedIngredient(int id) const{return id>=0 && id<ingredientCount && biasPool()[id];}
    int drawIngredient(){
        const auto target=biasPool();int inside=0,outside=0;
        for(int i=0;i<ingredientCount;++i)if(displayed(i)){if(target[i])++inside;else ++outside;}
        const bool pickTarget=inside>0 && (outside==0 || std::bernoulli_distribution(biasChance/100.0)(random));
        std::array<int,ingredientCount> weights{};int alternatives=0;
        for(int i=0;i<ingredientCount;++i)if(displayed(i) && i!=batchKind)++alternatives;
        for(int i=0;i<ingredientCount;++i)if(displayed(i)){
            if(inside){if(target[i]==pickTarget)weights[i]=ingredientWeight(i);}
            else if(i!=batchKind || !alternatives)weights[i]=ingredientWeight(i);
        }
        if(std::accumulate(weights.begin(),weights.end(),0)==0)return -1;
        return std::discrete_distribution<int>(weights.begin(),weights.end())(random);
    }
    bool placeRegion(int r){
        bool any=false;for(int i=0;i<ingredientCount;++i)if(taste::regionFor(i)==r && (owned&ingredientBit(i))){equipped|=ingredientBit(i);any=true;}
        dirty|=any;return any;
    }
    int ingredientWeight(int i) const {
        if(!displayed(i))return 0;
        int weight=1+(i==favorite?2:0);
        if(focusedRegion>=0){
            const int r=focusedRegion,offset=r*7;
            if(taste::regionFor(i)==r)weight+=3;
            if(!regionServings[offset+2] && i==egg)weight+=2;
            if(!regionServings[offset+3] && taste::vegetable(i,r!=0))weight+=2;
            if(!regionServings[offset+5] && taste::meat(i))weight+=2;
        }
        return weight;
    }
    int rollAroma(){
        const int tier=spatulaTier(),chance=tier==3?35:(tier==2?20:0);
        if(!chance || std::uniform_int_distribution<int>(0,99)(random)>=chance)return 0;
        const int amount=tier==3?5:3;aromaBank=std::min(aromaBank,INT_MAX-amount)+amount;dirty=true;return amount;
    }
    bool prefer(int id){
        if(!displayed(id))return false;
        preferredSlot=focusedRegion=-1;
        if(favorite==id){const int index=biasIndex(biasChance);if(index==3)favorite=-1;else biasChance=biasRates[index+1];}
        else favorite=id;
        remaining=0;dirty=true;return true;
    }
    bool ownsStaple(int id) const{return id>=0 && id<stapleCount && (ownedStaples&stapleBit(id));}
    bool buyStaple(int id){
        if(id<0 || id>=stapleCount || ownsStaple(id) || coins<staplePrices[id])return false;
        coins-=staplePrices[id];ownedStaples|=stapleBit(id);dirty=true;return true;
    }
    bool toggleStaple(int id){
        if(!ownsStaple(id))return false;
        const unsigned next=selectedStaples^stapleBit(id);if(!next)return false;
        selectedStaples=next;
        const int current=singleStaple(potStaples);stapleCursor=current>=0?(current+1)%stapleCount:0;
        dirty=true;return true;
    }
    void setMode(StapleMode mode){stapleMode=mode;dirty=true;}
    void preferRecipe(int id){targetRecipe=targetRecipe==id?-1:id;dirty=true;}
    unsigned nextStaples(){
        unsigned pool=selectedStaples&ownedStaples&allStaples;if(!pool)pool=stapleBit(rice);
        if(stapleMode==StapleMode::mixed)return pool;
        if(stapleMode==StapleMode::ordered){
            for(int offset=0;offset<stapleCount;++offset){
                const int id=(stapleCursor+offset)%stapleCount;
                if(pool&stapleBit(id)){stapleCursor=(id+1)%stapleCount;return stapleBit(id);}
            }
        }
        std::array<int,stapleCount> weights{};
        for(int i=0;i<stapleCount;++i)if(pool&stapleBit(i))
            weights[i]=1+(focusedRegion>=0 && (!regionServings[focusedRegion*7+4] || (preferredSlot>=0 && preferredSlot%7==4)) && i!=rice?2:0);
        return stapleBit(std::discrete_distribution<int>(weights.begin(),weights.end())(random));
    }
    bool hasSauce() const {for(int k=0;k<ingredientCount;++k)if(isWet(k) && portions[k])return true;return false;}
    int season(){
        if(paused)return -1;
        if(full())return -1;
        if(hasSauce())stir(2);
        if(remaining<=0 || !displayed(batchKind)){
            batchKind=drawIngredient();
            if(batchKind<0){remaining=0;return -1;}
            remaining=std::uniform_int_distribution<int>(2,4)(random);
        }
        --remaining;if(portions[batchKind]==INT_MAX)return -1;
        ++portions[batchKind];dirty=true;return batchKind;
    }
    void stir(int amount){if(hasSauce()){blend=std::min(90,blend+amount);dirty=true;}}
    int requiredTosses() const {
        const auto amounts=std::accumulate(portions.begin(),portions.end(),0LL);
        return minimumTosses+int(std::min(5LL,amounts/48));
    }
    bool advance(Action action,int completedHeavyMs=0){
        if(paused)return false;dirty=true;
        const bool finishedHeavy=action==Action::heavyToss,caught=action!=Action::key;
        if(caught){if(tosses<INT_MAX)++tosses;stir(30);}
        const int needed=requiredTosses(),tossProgress=(batchSize+needed-1)/needed;
        if(progress<batchSize)progress+=caught?tossProgress:1;
        if(!finishedHeavy && (progress<batchSize || !caught || tosses<needed)){progress=std::min(progress,batchSize);return false;}
        const int duration=finishedHeavy?(completedHeavyMs>0?completedHeavyMs:heavyTarget):0;
        lastSlot=taste::choose(portions,potStaples,finishedHeavy,focusedRegion,regionServings,preferredSlot);
        progress=finishedHeavy?0:progress-batchSize;tosses=0;heavyWorked=heavyTarget=0;heavyQualified=false;
        lastPortions=portions;lastStaples=potStaples;lastDish=dishFor(portions,potStaples);
        discovery=regionServings[lastSlot]==0;
        lastReward={};lastReward.base=taste::base(lastSlot);lastReward.region=lastSlot/7;lastReward.slot=lastSlot%7;
        const auto fee=addOnFee(portions);lastReward.extras=fee.total();lastReward.amountTier=fee.tier;
        lastReward.tier=std::min(heavyRewardTier(duration),panTier());lastReward.heavy=heavyRewardCoins[lastReward.tier];
        lastReward.aroma=aromaBank;aromaBank=0;
        if(discovery){lastReward.bonus=taste::bonus(lastSlot);regionFirst[lastSlot]=portions;regionStaples[lastSlot]=potStaples;}
        if(regionServings[lastSlot]<INT_MAX)++regionServings[lastSlot];
        if(discovery && regionDone(lastSlot/7)==7)lastReward.completedRegions=1u<<(lastSlot/7);
        portions={};blend=0;potStaples=nextStaples();
        coins=std::min(coins,std::numeric_limits<std::int64_t>::max()-lastReward.total())+lastReward.total();
        return true;
    }
    bool select(const Decoration& item){
        const bool remove=(equipped&item.mask)!=0;
        if(taste::giftRegion(item.mask)>=0 && !(owned&item.mask))return false;
        if(!(owned&item.mask)){if(coins<item.price)return false;coins-=item.price;owned|=item.mask;}
        if(item.shelf!=Shelf::ingredients)for(const auto& other:catalog)if(other.shelf==item.shelf)equipped&=~other.mask;
        if(remove)equipped&=~item.mask;else equipped|=item.mask;
        if(!displayed(favorite))favorite=-1;
        if(!displayed(batchKind)){batchKind=-1;remaining=0;}
        dirty=true;return true;
    }
    bool save();
    Portions portions{},lastPortions{};
    InputSettings controls;
    int preferredSlot=-1,biasChance=80;
    int codexVersion=2,focusedRegion=-1,regionPage=0,lastSlot=-1,aromaBank=0;
    unsigned claimedRegionRewards=0;
    std::array<int,taste::count> regionServings{};
    std::array<Portions,taste::count> regionFirst{};
    std::array<unsigned,taste::count> regionStaples{};
    Portions firstSpicyRecipe{};
    ServingReward lastReward;
    int economyVersion=3;
    unsigned ownedStaples=1,cosmeticRewards=0,firstSpicyStaples=1;
    bool secretSpicyUnlocked=false;
    std::array<Portions,recipeCount> firstRecipe{};
    std::array<int,recipeCount> servings{};
    std::array<unsigned,recipeCount> firstStaples{};
    int tosses=0,heavyWorked=0,heavyTarget=0;
    bool heavyQualified=false;
    unsigned selectedStaples=1,potStaples=1,lastStaples=1;
    StapleMode stapleMode=StapleMode::ordered;
    int stapleCursor=1,targetRecipe=-1,kitchenTab=0;
    int favorite=-1,batchKind=-1,remaining=0,blend=0,lastDish=-1;
    bool discovery=false;
    std::mt19937 random{std::random_device{}()};
    std::filesystem::path file;
    std::int64_t coins=0;
    ItemMask owned=0,equipped=0;
    int progress=0,scale=100,x=INT_MIN,y=INT_MIN;
    bool paused=false,dirty=false;
};
