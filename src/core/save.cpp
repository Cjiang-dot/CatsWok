#include "game.h"
#include <cstdio>
#include <fstream>
#include <sstream>
#include <system_error>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif

Game::Game(std::filesystem::path path, bool loadExisting):file(std::move(path)){
    for(int i=0;i<recipeCount;++i)firstStaples[i]=recipeStaples(i);
    std::ifstream input;if(loadExisting)input.open(file);const bool existing=input.is_open();
    economyVersion=existing?0:3;codexVersion=existing?0:2;dirty=!existing;
    std::string line;int heavyTiming=1;bool hasOwnedStaples=false;
    while(std::getline(input,line)){
        std::istringstream row(line);std::string key;std::int64_t value=0;
        if(!(row>>key>>value))continue;
        if(key=="preferred_slot")preferredSlot=value>=0 && value<taste::count?int(value):-1;
        else if(key=="bias_chance")biasChance=biasRates[biasIndex(int(value))];
        else if(key=="input_toss_mode")controls.toss=value==2?TossControl::both:(value==1?TossControl::keyboard:TossControl::mouse);
        else if(key=="input_key_vk")controls.key.vk=value>0 && value<255?unsigned(value):0x20;
        else if(key=="input_key_scan")controls.key.scan=unsigned(std::clamp<std::int64_t>(value,0,255));
        else if(key=="input_key_flags")controls.key.flags=unsigned(value)&6;
        else if(key=="input_mouse_add")controls.mouseAdd=unsigned(value)&7;
        else if(key=="input_gesture"){
            controls.gesture=value<500?MouseGesture::uniform:MouseGesture::slowFast;
            dirty|=value!=0 && value!=1000;
        }
        else if(key=="codex_version")codexVersion=int(value);
        else if(key=="focused_region")focusedRegion=value>=0 && value<5?int(value):-1;
        else if(key=="region_page")regionPage=int(std::clamp<std::int64_t>(value,0,4));
        else if(key=="claimed_region_rewards")claimedRegionRewards=unsigned(value)&31;
        else if(key=="aroma_bank")aromaBank=int(std::clamp<std::int64_t>(value,0,INT_MAX));
        else if(key=="last_slot")lastSlot=value>=0 && value<taste::count?int(value):-1;
        else if(key=="region_entry" && value>=0 && value<taste::count){
            const int id=int(value);std::int64_t n=0;unsigned staples=1;row>>n>>staples;
            regionServings[id]=int(std::clamp<std::int64_t>(n,0,INT_MAX));regionStaples[id]=(staples&allStaples)?staples&allStaples:1;
            for(auto& portion:regionFirst[id]){std::int64_t amount=0;if(!(row>>amount))break;portion=int(std::clamp<std::int64_t>(amount,0,INT_MAX));}
        }else if(key=="economy_version")economyVersion=int(std::clamp<std::int64_t>(value,0,INT_MAX));
        else if(key=="owned_staples"){
            ownedStaples=0;hasOwnedStaples=true;
            do{if(value>=0 && value<stapleCount)ownedStaples|=stapleBit(int(value));}while(row>>value);
        }else if(key=="cosmetic_rewards")cosmeticRewards=unsigned(value)&allCosmeticRewards;
        else if(key=="secret_spicy_unlocked")secretSpicyUnlocked=value==1;
        else if(key=="secret_spicy_staples")firstSpicyStaples=unsigned(value)&allStaples;
        else if(key=="secret_spicy_portions"){
            for(auto& n:firstSpicyRecipe){std::int64_t amount=0;if(!(row>>amount))break;n=int(std::clamp<std::int64_t>(amount,0,INT_MAX));}
        }else if(key=="progress")progress=int(std::clamp<std::int64_t>(value,0,batchSize));
        else if(key=="coins")coins=std::max<std::int64_t>(0,value);
        else if(key=="owned")owned=ItemMask(value);
        else if(key=="equipped")equipped=ItemMask(value);
        else if(key=="scale")scale=int(std::clamp<std::int64_t>(value,65,140));
        else if(key=="x" && value>=INT_MIN && value<=INT_MAX)x=int(value);
        else if(key=="y" && value>=INT_MIN && value<=INT_MAX)y=int(value);
        else if(key=="paused")paused=value==1;
        else if(key=="tosses")tosses=int(std::clamp<std::int64_t>(value,0,INT_MAX));
        else if(key=="heavyWorked")heavyWorked=int(std::clamp<std::int64_t>(value,0,5000));
        else if(key=="heavyTarget")heavyTarget=value?int(std::clamp<std::int64_t>(value,1000,5000)):0;
        else if(key=="heavyTiming")heavyTiming=int(std::clamp<std::int64_t>(value,1,2));
        else if(key=="heavyQualified")heavyQualified=value==1;
        else if(key=="favorite")favorite=value>=0 && value<ingredientCount?int(value):-1;
        else if(key=="blend")blend=int(std::clamp<std::int64_t>(value,0,90));
        else if(key=="lastDish")lastDish=value>=0 && value<recipeCount?int(value):-1;
        else if(key=="batchKind")batchKind=value>=0 && value<ingredientCount?int(value):-1;
        else if(key=="remaining")remaining=int(std::clamp<std::int64_t>(value,0,3));
        else if(key=="selectedStaples")selectedStaples=unsigned(value)&allStaples;
        else if(key=="potStaples")potStaples=unsigned(value)&allStaples;
        else if(key=="lastStaples")lastStaples=unsigned(value)&allStaples;
        else if(key=="stapleMode")stapleMode=StapleMode(std::clamp<std::int64_t>(value,0,2));
        else if(key=="stapleCursor")stapleCursor=int(std::clamp<std::int64_t>(value,0,stapleCount-1));
        else if(key=="targetRecipe")targetRecipe=value>=0 && value<recipeCount?int(value):-1;
        else if(key=="kitchenTab")kitchenTab=int(std::clamp<std::int64_t>(value,0,5));
        else if(key=="entryStaples" && value>=0 && value<recipeCount){
            unsigned mask=1;if(row>>mask)firstStaples[int(value)]=mask&allStaples;
        }else if(key=="pot" || (key=="entry" && value>=0 && value<recipeCount)){
            auto& amounts=key=="pot"?portions:firstRecipe[int(value)];
            if(key=="entry"){int n=0;row>>n;servings[int(value)]=std::max(0,n);}
            // Older saves have eight ingredients on each line. Missing
            // columns stay zero; never read into the next save record.
            for(auto& n:amounts){std::int64_t amount=0;if(!(row>>amount))break;n=int(std::clamp<std::int64_t>(amount,0,INT_MAX));}
        }
    }
    const int refund=((owned&2)?50:0)+((owned&4)?70:0)+((owned&retiredFrogHat)?80:0);
    if(refund){coins=std::min(coins,std::numeric_limits<std::int64_t>::max()-refund)+refund;dirty=true;}
    ItemMask valid=0;for(const auto& item:catalog)valid|=item.mask;
    if(!(owned&ingredientBit(scallion)))equipped|=ingredientBit(scallion);
    owned=(owned&valid)|ingredientBit(scallion);equipped&=owned;
    if(!displayed(favorite))favorite=-1;
    if(!selectedStaples)selectedStaples=1;if(!potStaples)potStaples=1;if(!lastStaples)lastStaples=1;
    if(heavyTiming<2 && heavyTarget>0){
        heavyWorked=std::min(5000,(heavyWorked*5+1)/3);heavyTarget=std::min(5000,(heavyTarget*5+1)/3);dirty=true;
    }
    heavyWorked=std::min(heavyWorked,heavyTarget);
    if(existing && !hasOwnedStaples){
        ownedStaples|=selectedStaples|potStaples;
        if(lastDish>=0)ownedStaples|=lastStaples;
        for(int i=0;i<recipeCount;++i)if(servings[i])ownedStaples|=firstStaples[i];
        dirty=true;
    }
    if(economyVersion<3){economyVersion=3;dirty=true;}
    if(existing && codexVersion<2)ownedStaples|=selectedStaples|potStaples;
    ownedStaples=(ownedStaples&allStaples)|stapleBit(rice);
    selectedStaples&=ownedStaples;if(!selectedStaples)selectedStaples=stapleBit(rice);
    potStaples&=ownedStaples;if(!potStaples)potStaples=stapleBit(rice);
    if(!firstSpicyStaples)firstSpicyStaples=stapleBit(rice);
    unsigned earned=secretSpicyUnlocked?chiliHoodReward:0;
    for(int i=0;i<recipeCount;++i)if(servings[i])earned|=recipeRewards[i].cosmetic;
    if((cosmeticRewards|earned)!=cosmeticRewards){cosmeticRewards|=earned;dirty=true;}
    if(codexVersion<2){
        for(int old=0;old<recipeCount;++old)if(servings[old]){
            const int id=taste::migration[old];
            if(!regionServings[id]){regionFirst[id]=firstRecipe[old];regionStaples[id]=firstStaples[old];}
            regionServings[id]=int(std::min<long long>(INT_MAX,1LL*regionServings[id]+servings[old]));
        }
        if(lastDish>=0)lastSlot=taste::migration[lastDish];
        codexVersion=2;targetRecipe=-1;dirty=true;
    }
    for(int r=0;r<5;++r)if(claimedRegionRewards&(1u<<r))owned|=taste::gifts[r];
}

    bool Game::save(){
        if(!dirty)return true;
        std::error_code error;std::filesystem::create_directories(file.parent_path(),error);if(error)return false;
        auto pending=file;pending+=L".tmp";
        {
            std::ofstream out(pending,std::ios::trunc);
            out<<"format 4\neconomy_version "<<economyVersion<<"\nowned_staples";
            for(int i=0;i<stapleCount;++i)if(ownsStaple(i))out<<' '<<i;
            out<<"\ncosmetic_rewards "<<cosmeticRewards<<"\nsecret_spicy_unlocked "<<secretSpicyUnlocked
               <<"\nsecret_spicy_staples "<<firstSpicyStaples<<"\nsecret_spicy_portions 0";
            for(int n:firstSpicyRecipe)out<<' '<<n;
            out<<"\nprogress "<<progress<<"\ncoins "<<coins<<"\nowned "<<owned<<"\nequipped "<<equipped
               <<"\nscale "<<scale<<"\nx "<<x<<"\ny "<<y<<"\npaused "<<paused
               <<"\nheavyWorked "<<heavyWorked<<"\nheavyTarget "<<heavyTarget<<"\nheavyTiming 2\nheavyQualified "<<heavyQualified
               <<"\ntosses "<<tosses<<"\nfavorite "<<favorite<<"\nblend "<<blend<<"\nlastDish "<<lastDish
               <<"\nbatchKind "<<batchKind<<"\nremaining "<<remaining
               <<"\nselectedStaples "<<selectedStaples<<"\npotStaples "<<potStaples<<"\nlastStaples "<<lastStaples
               <<"\nstapleMode "<<int(stapleMode)<<"\nstapleCursor "<<stapleCursor
               <<"\ntargetRecipe "<<targetRecipe<<"\nkitchenTab "<<kitchenTab<<"\npot 0";
            for(int n:portions)out<<' '<<n;out<<'\n';
            for(int i=0;i<recipeCount;++i)if(servings[i]){
                out<<"entry "<<i<<' '<<servings[i];for(int n:firstRecipe[i])out<<' '<<n;
                out<<"\nentryStaples "<<i<<' '<<firstStaples[i]<<'\n';
            }
            out<<"codex_version 2\nfocused_region "<<focusedRegion<<"\nregion_page "<<regionPage
               <<"\nclaimed_region_rewards "<<claimedRegionRewards<<"\naroma_bank "<<aromaBank<<"\nlast_slot "<<lastSlot<<'\n';
            out<<"input_toss_mode "<<int(controls.toss)<<"\ninput_key_vk "<<controls.key.vk<<"\ninput_key_scan "<<controls.key.scan
               <<"\ninput_key_flags "<<controls.key.flags<<"\ninput_mouse_add "<<controls.mouseAdd<<"\ninput_gesture "<<(controls.gesture==MouseGesture::uniform?0:1000)<<'\n';
            out<<"preferred_slot "<<preferredSlot<<"\nbias_chance "<<biasChance<<'\n';
            for(int i=0;i<taste::count;++i)if(regionServings[i]){
                out<<"region_entry "<<i<<' '<<regionServings[i]<<' '<<regionStaples[i];
                for(int n:regionFirst[i])out<<' '<<n;out<<'\n';
            }
            out.close();if(!out)return false;
        }
#ifdef _WIN32
        if(!MoveFileExW(pending.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
#else
        if(std::rename(pending.c_str(),file.c_str())!=0)
#endif
            return false;
        dirty=false;return true;
    }
