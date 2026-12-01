#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "core/game.h"
#include <cstdio>
#include <fstream>
#include <cstdlib>
void require(bool pass,const char* why){if(!pass){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
bool cook(Game& game){for(int i=0;i<8;++i)if(game.advance(Game::Action::toss))return true;return false;}
int main(){
    const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-economy-v2-"+std::to_wstring(GetCurrentProcessId()));
    std::filesystem::create_directories(root);
    Game fresh(root/L"fresh.txt");
    require(cook(fresh) && fresh.coins==25 && fresh.lastSlot==0 && fresh.lastReward.base==10 && fresh.lastReward.bonus==15,"First starter dish is not 10+15");
    require(cook(fresh) && fresh.coins==35 && fresh.lastReward.bonus==0,"Repeat dish pays first-discovery bonus twice");
    require(fresh.buyStaple(instantNoodles) && fresh.coins==15 && !fresh.toggleStaple(rice),"Staple purchase or last-selection protection failed");
    require(fresh.toggleStaple(instantNoodles),"Purchased staple cannot be selected");
    for(auto mode:{StapleMode::ordered,StapleMode::random,StapleMode::mixed}){
        fresh.stapleMode=mode;fresh.selectedStaples=allStaples;
        for(int i=0;i<100;++i)require((fresh.nextStaples()&~fresh.ownedStaples)==0,"A locked staple enters the cooking pool");
    }
    constexpr int base[2][7]={{10,12,15,14,16,22,28},{14,18,20,18,26,38,48}};
    for(int r=0;r<5;++r)for(int s=0;s<7;++s){
        Game game(root/L"never-save.txt");game.focusedRegion=r;game.ownedStaples=3;game.potStaples=3;
        game.regionServings.fill(1);game.regionServings[r*7+s]=0;
        Portions p{};p[scallion]=24;p[egg]=1;p[greens]=1;p[ham]=1;
        if(r){p[scallion]=1;for(int k=0;k<ingredientCount;++k)if(taste::regionFor(k)==r){p[k]=24;break;}}
        game.portions=p;const int first=r==0?(s<5?15:25):(s<5?20:35);
        require(cook(game) && game.lastSlot==r*7+s && game.lastReward.base==base[r!=0][s] && game.lastReward.bonus==first,"One of the 35 slots has wrong base or first reward");
        require(game.coins==base[r!=0][s]+first+addOnFee(p).total(),"Income does not equal its receipt rows");
        const auto snapshot=game.regionFirst[r*7+s];game.portions=p;game.portions[egg]+=1;
        require(cook(game) && game.lastReward.bonus==0 && game.regionFirst[r*7+s]==snapshot,"Repeat cooking repeats a bonus or overwrites first snapshot");
    }
    for(const auto boundary:std::array<std::pair<int,int>,11>{{{0,0},{1,2},{23,2},{24,4},{47,4},{48,7},{95,7},{96,11},{143,11},{144,15},{INT_MAX,15}}}){
        Portions p{};p[chilli]=boundary.first;require(addOnFee(p).volume==boundary.second,"Portion fee boundary is incorrect");
    }
    Portions p{};p[scallion]=p[salt]=1;require(addOnFee(p).quality==0,"Free scallion is included in paid variety count");
    p[egg]=1;require(addOnFee(p).quality==1,"Two paid basic ingredients do not add one coin");
    p.fill(INT_MAX);require(addOnFee(p).total()==30,"Extreme portions overflow or exceed surcharge cap");
    for(int pan=1;pan<=3;++pan)for(int ms:{2999,3000,4499,4500,5000}){
        Game game(root/L"never-save.txt");if(pan>=2)game.owned|=creamWok;if(pan==3)game.owned|=agedWok;
        game.portions[chilli]=24;game.aromaBank=12;
        const int tier=std::min(pan,ms<3000?1:(ms<4500?2:3));
        require(game.advance(Game::Action::heavyToss,ms) && game.lastReward.heavy==heavyRewardCoins[tier] && game.lastReward.aroma==12 && game.aromaBank==0,"Heavy tier or banked aroma payout is incorrect");
        require(game.coins==game.lastReward.total(),"Heavy receipt differs from awarded balance");
    }
    const auto legacyFile=root/L"legacy.txt";
    {std::ofstream out(legacyFile);out<<"economy_version 2\ncoins 12340\nowned_staples 0\nselectedStaples 32\nentry 0 5\n";}
    Game old(legacyFile);require(old.coins==12340 && old.ownsStaple(pancake) && old.regionServings[0]==5,"Old coins, selected staples or discoveries were lost");
    require(old.save(),"Migrated save cannot be written");Game again(legacyFile);
    require(again.coins==12340 && again.regionServings[0]==5 && again.codexVersion==2,"Migration repeats after restart");
    again.potStaples=1;require(cook(again) && again.lastReward.bonus==0,"Migrated discovery receives retrospective first coins");
    Game limit(root/L"limit.txt");limit.coins=std::numeric_limits<std::int64_t>::max();
    require(cook(limit) && limit.coins==std::numeric_limits<std::int64_t>::max(),"Serving overflows maximum balance");
    require(catalog[salt].price==10 && catalog[egg].price==20 && catalog[hairyCrab].price==150 && catalog[36].price==150 && catalog[38].price==420,"Existing store prices changed");
    for(const auto& item:std::filesystem::directory_iterator(root))std::filesystem::remove(item.path());std::filesystem::remove(root);
    std::puts("All 35 prices, first rewards, immutable snapshots, fee boundaries, pan tiers, migration and overflow passed.");
}
