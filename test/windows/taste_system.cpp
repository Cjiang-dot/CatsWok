#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/art.h"
#include "platform/windows/kitchen_render.h"
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include "../fixture_content.h"

void require(bool pass,const char* reason){if(!pass){std::fprintf(stderr,"%s\n",reason);std::exit(1);}}
bool cook(Game& game){for(int i=0;i<8;++i)if(game.advance(Game::Action::toss))return true;return false;}
int main(){
    Gdiplus::GdiplusStartupInput startup;ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-taste-test-"+std::to_wstring(GetCurrentProcessId()));
        std::filesystem::create_directories(root);
        Game defaults(root/L"defaults");require(fixture::starter(defaults),"Default inventory");
        std::array<int,35> empty{};PortionBag p{};p[fixture::food("chilli")]=24;p[fixture::food("scallion")]=1;p[fixture::food("egg")]=1;p[fixture::food("ham")]=1;
        auto records=empty;
        for(int wanted:{13,12,11,10,9,8,7}){const int id=taste::choose(p,Staples(fixture::base("instant-noodles")),false,1,records);require(id==wanted,"Focused region does not collect rarest missing satisfied slot first");++records[id];}
        require(taste::choose(p,Staples(fixture::base("instant-noodles")),false,1,records)==13,"Completed page does not return to highest matching slot");
        for(int r=1;r<5;++r){PortionBag single{};for(int k=0;k<ingredientCount();++k)if(taste::regionFor(k)==r){single[k]=24;break;}
            require(taste::choose(single,Staples(fixture::base("rice")),false,-1,empty)/7==r,"A flavor-only pot escaped its region");
            require(taste::matches(r,single,Staples(fixture::base("rice")),false)&64,"Starter pan capacity cannot satisfy concentrated graduation");
        }
        p={};p[fixture::food("egg")]=1;require(taste::choose(p,Staples(fixture::base("rice")),false,3,empty)==2,"Focus selects a region absent from actual pot");
        p[fixture::food("chilli")]=1;p[fixture::food("soy")]=1;require(taste::choose(p,Staples(fixture::base("rice")),false,-1,empty)/7==1,"Equal flavor amounts do not break ties by region ID");
        records=empty;for(int i=7;i<14;++i)records[i]=1;require(taste::choose(p,Staples(fixture::base("rice")),false,-1,records)/7==2,"New slots in another eligible region do not take priority");
        p={};p[fixture::food("chilli")]=1;p[fixture::food("scallion")]=1;require(taste::matches(1,p,Staples(fixture::base("rice")),false)&8,"Scallion is not a flavor-region vegetable");
        require(!(taste::matches(0,p,Staples(fixture::base("rice")),false)&8),"Scallion incorrectly fills starter vegetable slot");
        p={};p[fixture::food("chilli")]=14;p[fixture::food("egg")]=86;require(taste::choose(p,Staples(fixture::base("rice")),false,0,empty)/7==0,"Starter fallback below 15 percent is unavailable");
        p[fixture::food("chilli")]=15;p[fixture::food("egg")]=85;require(taste::choose(p,Staples(fixture::base("rice")),false,0,empty)/7==1,"15 percent boundary incorrectly admits starter region");

        Game game(root/L"new.txt");game.random.seed(91);game.coins=500;
        require(game.capacity()==48 && game.requiredTosses()==3 && game.spatulaTier()==1,"Fresh equipment tiers or toss count changed");
        PortionBag mound{};mound[fixture::food("egg")]=48;kitchen::Motion starter;starter.heavyThresholdScale=.68f;starter.heavyCapacity=48;starter.restorePot(mound);
        require(starter.isHeavy(),"A full starter pan never reaches its lower heavy trigger");
        mound[fixture::food("egg")]=108;kitchen::Motion second;second.heavyCapacity=108;second.restorePot(mound);
        require(second.isHeavy() && second.heavySeconds()>=3.f && second.heavySeconds()<4.5f,"Tier 2 full pan cannot produce its second heavy tier");
        kitchen::Motion standard,efficient;standard.restorePot(mound,0,0,5000,true);efficient.restorePot(mound,0,0,5000,true);efficient.heavyEfficiency=1.30f;
        for(int i=0;i<60;++i){standard.now=efficient.now=(i+1)*.016;const kitchen::Vec delta{i%2?8.f:-8.f,0};standard.pointer(delta,.016f);efficient.pointer(delta,.016f);}
        require(standard.heavyWorked>0 && std::abs(efficient.heavyWorked/standard.heavyWorked-1.30f)<.01f && efficient.heavyTarget==standard.heavyTarget,"Spatula efficiency changes heavy tier duration instead of charging speed");
        for(int i=0;i<200;++i){game.season();game.advance(Game::Action::key);}
        require(taste::total(game.portions)==48 && game.progress==100 && game.coins==500 && game.full(),"Full pan adds invisible portions or auto-serves from typing");
        require(game.requiredTosses()==4 && cook(game),"Full starter pan cannot serve with ordinary tosses");
        require(game.lastReward.total()==game.lastReward.base+game.lastReward.extras+game.lastReward.bonus+game.lastReward.heavy+game.lastReward.aroma,"Receipt sum differs from actual reward");
        require(game.select(fixture::handle("core:wok/cream")) && game.panTier()==2 && game.capacity()==108,"Purchased cream pan does not activate tier 2");
        game.inventory.reset(plugins::Kind::wok);require(game.panTier()==2,"Unequipping pan removes owned performance");
        game.regionServings.fill(1);
        require(game.claimRegion(2) && game.panTier()==3 && game.capacity()==INT_MAX && !game.claimRegion(2),"Region gift claim is repeatable or tier 3 capacity is absent");
        require(game.claimRegion(4) && game.spatulaTier()==3,"Wide spatula reward does not enable tier 3");
        game.inventory.reset(plugins::Kind::spatula);require(game.spatulaTier()==3,"Spatula performance follows appearance instead of ownership");
        game.focusedRegion=1;game.select(game.foodHandle(fixture::food("chilli")));game.select(game.foodHandle(fixture::food("egg")));game.regionServings.fill(0);game.regionFirst={};game.regionStaples={};
        require(game.ingredientWeight(fixture::food("chilli"))==4 && game.ingredientWeight(fixture::food("egg"))==3 && game.ingredientWeight(fixture::food("beef"))==0,"Focus weights escaped displayed food or use wrong bonuses");
        int procs=0;for(int i=0;i<10000;++i)procs+=game.rollAroma()>0;
        require(procs>3200 && procs<3800 && game.aromaBank==procs*5,"Tier 3 crit rate or cumulative bonus is incorrect");
        fixture::allStaples(game);game.selectedStaples.items={fixture::base("rice"),fixture::base("instant-noodles")};game.stapleMode=StapleMode::random;
        int riceDrawn=0,noodlesDrawn=0;for(int i=0;i<5000;++i){auto mask=game.nextStaples();riceDrawn+=mask==Staples(fixture::base("rice"));noodlesDrawn+=mask==Staples(fixture::base("instant-noodles"));require(mask==Staples(fixture::base("rice")) || mask==Staples(fixture::base("instant-noodles")),"Focused staples escaped selected pool");}
        require(noodlesDrawn>riceDrawn*2,"Missing staple slot does not bias non-rice probability");
        game.portions={};game.portions[fixture::food("chilli")]=24;game.potStaples=Staples(fixture::base("instant-noodles"));game.coins=0;
        require(game.advance(Game::Action::heavyToss,5000) && game.lastReward.heavy==25 && game.lastReward.aroma==procs*5 && game.coins==game.lastReward.total(),"Highest heavy tier or saved aroma is lost at settlement");
        require(game.aromaBank==0 && game.lastReward.bonus==35,"Aroma not cleared or new-slot bonus wrong");
        require(game.save(),"New region save failed");Game restored(game.file);
        require(restored.regionServings==game.regionServings && restored.focusedRegion==1 && restored.inventory.ownedIds==game.inventory.ownedIds && restored.regionFirst==game.regionFirst,"Region snapshots, focus or reward equipment did not persist");
        for(int tier=1;tier<=3;++tier){Game lower(root/(L"lower"+std::to_wstring(tier)));if(tier>=2)fixture::grant(lower,"core:wok/cream");if(tier==3)fixture::grant(lower,"core:wok/aged");
            lower.portions[fixture::food("chilli")]=24;require(lower.advance(Game::Action::heavyToss,5000) && lower.lastReward.tier==tier && lower.lastReward.heavy==heavyRewardCoins[tier],"Heavy reward bypasses unlocked pan tier");
        }
        std::fill(p.begin(),p.end(),100);require(addOnFee(p).total()==30,"Addon fee exceeds cap");p={};p[fixture::food("scallion")]=1;p[fixture::food("salt")]=1;require(addOnFee(p).quality==0,"Free scallion counted as a paid 10-75 ingredient");
        for(int r=0;r<5;++r)require(!Game(root/L"locked").select(game.registry->gifts[r]),"Locked regional costume can be bought for zero coins");

        backkitchen::UI ui;game.kitchenTab=4;require(ui.maximum(game,650)==0,"Region wall scrolls vertically");
        game.regionPage=0;ui.key(game,VK_LEFT,650);require(game.regionPage==4 && game.kitchenTab==4,"Region keyboard navigation changed main tab");
        ui.flipRegion(game,1);require(game.regionPage==0,"Region pages do not wrap");
        const float fit=ui.regionFit(480);game.focusedRegion=-1;game.regionPage=1;
        ui.click(game,803*(1-fit)/2+70*fit,122*(1-fit)+250*fit,803,480);
        require(game.focusedRegion==1,"Compact regional layout uses stale click coordinates");
        backkitchen::Raster raster;require(raster.resize(803,650),"UI raster allocation failed");backkitchen::PageCache cache;
        for(int r=0;r<5;++r){game.regionPage=r;require(cache.draw(raster.dc,ui,game,803,650,1,0),"Region page rendering failed");}
        auto builds=cache.builds;game.regionServings[0]++;require(cache.draw(raster.dc,ui,game,803,650,1,0) && cache.builds==builds+1,"Region cache ignores discovery changes");
        Game guide(root/L"guide");guide.coins=0;ui.guideRegion(guide,1);require(guide.kitchenTab==1 && ui.focus>=0,"Buy guide does not navigate to seasoning");
        fixture::grant(guide,"core:ingredient/chilli");guide.kitchenTab=4;ui.guideRegion(guide,1);require(guide.displayed(fixture::food("chilli")),"One-click regional placement fails");
        for(const auto& entry:std::filesystem::directory_iterator(root))std::filesystem::remove(entry.path());std::filesystem::remove(root);
        std::puts("35-slot rules, missing-first selection, snapshots, pan capacity, permanent upgrades, crits, regional UI and reward totals passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
