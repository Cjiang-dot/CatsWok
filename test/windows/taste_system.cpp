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
        const int rice=fixture::base("rice"),noodles=fixture::base("instant-noodles");
        const int wonton=fixture::base("wonton-wrapper"),dumpling=fixture::base("dumpling-wrapper");
        const int tofu=fixture::base("tofu"),beefCube=fixture::base("beef-cube");
        std::array<int,taste::count> empty{};

        // The stir-fry stall collects the rarest missing satisfied slot first.
        PortionBag p{};p[fixture::food("garlic")]=24;p[fixture::food("lard")]=1;p[fixture::food("egg")]=1;p[fixture::food("greens")]=1;p[fixture::food("ham")]=1;p[fixture::food("shrimp")]=1;
        auto records=empty;
        for(int wanted:{13,12,11,10,9,8,7}){const int id=taste::choose(p,Staples(noodles),false,0,records);require(id==wanted,"Focused stir-fry stall does not collect the rarest missing slot first");++records[id];}
        require(taste::choose(p,Staples(noodles),false,0,records)==13,"A completed half does not return to its highest matching slot");

        // Rice and noodle halves use their own seasoning groups.
        PortionBag garlic{};garlic[fixture::food("garlic")]=14;
        require(taste::matches(0,garlic,Staples(noodles),false)&(1u<<8),"Garlic does not count for the noodle half");
        require(!(taste::matches(0,garlic,Staples(rice),false)&(1u<<1)),"Garlic incorrectly counts for the rice half");
        PortionBag scallion{};scallion[fixture::food("scallion")]=14;
        require(taste::matches(0,scallion,Staples(rice),false)&(1u<<1),"Scallion does not count for the rice half");

        // The vegetable whitelist ignores the plugin tag for cilantro, pickles and scallion.
        const int greens=fixture::food("greens"), garlicId=fixture::food("garlic");
        require(ingredient(greens).displayScale==1.5f &&
                std::abs(art::kitchenPieceScale(greens)/art::ingredientPieceScale(greens)-1.5f)<.001f &&
                art::kitchenPieceScale(garlicId)==art::ingredientPieceScale(garlicId),
                "The greens display scale must apply only to the configured ingredient");
        PortionBag veg{};veg[greens]=1;
        require(taste::matches(0,veg,Staples(rice),false)&(1u<<3),"A whitelisted vegetable fills the vegetable slot");
        for(const char* excluded:{"scallion","cilantro","pickled-beans","preserved-mustard"}){
            PortionBag none{};none[fixture::food(excluded)]=1;
            require(!(taste::matches(0,none,Staples(rice),false)&(1u<<3)),"An excluded topping fills the vegetable slot");
        }

        // The soup pot gate decides which stall takes a rice or noodle pot.
        PortionBag soup{};soup[fixture::food("vinegar")]=1;
        require(taste::matches(1,soup,Staples(rice),false,false)==0,"A closed soup pot still admits the hot soup stall");
        require(taste::matches(1,soup,Staples(rice),false,true)!=0,"An open soup pot refuses the hot soup stall");
        require(taste::choose(soup,Staples(rice),false,-1,empty,-1,false,false)==0,"A closed soup pot still draws a soup dish");
        require(taste::choose(soup,Staples(rice),false,-1,empty,-1,true,true)>=taste::dishAt(1,0),"An open soup pot ignores the draw");

        // Wrapper skins: wonton only boils, dumpling skin boils or pan-fries.
        require(taste::matches(1,soup,Staples(wonton),false,true)&(1u<<5),"A wonton skin does not own the wonton slot");
        require(taste::matches(1,soup,Staples(dumpling),false,true)&(1u<<6),"A dumpling skin does not own the boiled dumpling slot");
        require(taste::matches(0,soup,Staples(dumpling),false)&(1u<<14),"A dumpling skin does not own the pan-fried slot");
        require(taste::matches(0,soup,Staples(wonton),false)==0,"A wonton skin escaped into the stir-fry stall");
        require(taste::choose(soup,Staples(dumpling),false,-1,empty,-1,false,false)==taste::dishAt(0,14),"A busy soup pot does not pan-fry the dumpling skin");
        // Skins never reach the signature slot through the heavy path.
        PortionBag heavy{};heavy[fixture::food("vinegar")]=15;
        require(!(taste::matches(1,heavy,Staples(wonton),true,true)&(1u<<7)),"A skin reached the signature slot through a heavy wok");
        PortionBag rich{};rich[fixture::food("vinegar")]=24;rich[fixture::food("spice13")]=1;
        require(taste::matches(1,rich,Staples(wonton),false,true)&(1u<<7),"A skin cannot reach the signature slot through seasoning");

        // Non-staple mains only enter their own stall.
        require(taste::matches(2,soup,Staples(tofu),false)!=0,"Tofu cannot enter the griddle stall");
        require(taste::matches(3,soup,Staples(tofu),false)==0,"Tofu escaped into the grill stall");
        require(taste::matches(3,soup,Staples(beefCube),false)!=0,"Cubed beef cannot enter the grill stall");
        // The beef theme slot is a topping again: sliced beef or offal, never the pot's own base.
        PortionBag sliced{};sliced[fixture::food("beef")]=1;
        require(taste::matches(2,sliced,Staples(tofu),false)&(1u<<5),"Sliced beef does not fill the griddle theme slot");
        PortionBag offal{};offal[fixture::food("offal")]=1;
        require(taste::matches(3,offal,Staples(beefCube),false)&(1u<<5),"Beef offal does not fill the grill theme slot");
        PortionBag pork{};pork[fixture::food("pork")]=1;
        require(!(taste::matches(2,pork,Staples(tofu),false)&(1u<<5)),"Pork filled the beef theme slot");
        require(!(taste::matches(3,PortionBag{},Staples(beefCube),false)&(1u<<5)),"The cubed beef base filled its own theme slot");
        PortionBag squid{};squid[fixture::food("squid")]=1;
        require(taste::matches(2,squid,Staples(tofu),false)&(1u<<4),"Squid does not count as seafood");

        // A dish preference names the cooking method for a dumpling skin.
        require(taste::choose(soup,Staples(dumpling),false,-1,empty,taste::dishAt(0,14),true,true)==taste::dishAt(0,14),"A pan-fried preference is ignored");
        require(taste::choose(soup,Staples(dumpling),false,-1,empty,taste::dishAt(1,6),true,true)==taste::dishAt(1,6),"A boiled preference is ignored");

        // Legacy 35-slot saves map slot by slot; the northern page is dropped.
        require(taste::legacySlot[0]==0 && taste::legacySlot[6]==6 && taste::legacySlot[21]==7 && taste::legacySlot[13]==36 &&
                taste::legacySlot[14]==23 && taste::legacySlot[28]==-1,"The legacy slot map changed");

        Game game(root/L"new.txt");game.random.seed(91);game.coins=500;
        require(game.capacity()==108 && game.requiredTosses()==3 && game.spatulaTier()==1,"Fresh equipment tiers or toss count changed");
        PortionBag mound{};mound[fixture::food("egg")]=108;kitchen::Motion starter;starter.heavyTier=1;starter.heavyCapacity=108;starter.restorePot(mound);
        require(starter.isHeavy(),"A full starter pan never reaches its lower heavy trigger");
        mound[fixture::food("egg")]=216;kitchen::Motion second;second.heavyTier=2;second.heavyCapacity=216;second.restorePot(mound);
        require(second.isHeavy() && second.heavySeconds()>=3.f && second.heavySeconds()<4.5f,"Tier 2 full pan cannot produce its second heavy tier");
        kitchen::Motion standard,efficient;standard.restorePot(mound,0,0,5000,true);efficient.restorePot(mound,0,0,5000,true);efficient.heavyEfficiency=1.30f;
        for(int i=0;i<60;++i){standard.now=efficient.now=(i+1)*.016;const kitchen::Vec delta{i%2?8.f:-8.f,0};standard.pointer(delta,.016f);efficient.pointer(delta,.016f);}
        require(standard.heavyWorked>0 && std::abs(efficient.heavyWorked/standard.heavyWorked-1.30f)<.01f && efficient.heavyTarget==standard.heavyTarget,"Spatula efficiency changes heavy tier duration instead of charging speed");
        for(int i=0;i<400;++i){game.season();game.advance(Game::Action::key);}
        require(taste::total(game.portions)==108 && game.progress==100 && game.coins==500 && game.full(),"Full pan adds invisible portions or auto-serves from typing");
        require(game.requiredTosses()==5 && cook(game),"Full starter pan cannot serve with ordinary tosses");
        require(game.lastReward.total()==game.lastReward.base+game.lastReward.extras+game.lastReward.bonus+game.lastReward.heavy+game.lastReward.aroma,"Receipt sum differs from actual reward");
        require(game.select(fixture::handle("core:wok/cream")) && game.panTier()==2 && game.capacity()==216,"Purchased cream pan does not activate tier 2");
        game.inventory.reset(plugins::Kind::wok);require(game.panTier()==2,"Unequipping pan removes owned performance");
        game.dishServings.fill(1);
        require(game.claimStall(2) && game.panTier()==3 && game.capacity()==INT_MAX && !game.claimStall(2),"Stall gift claim is repeatable or tier 3 capacity is absent");
        require(game.claimStall(1) && game.spatulaTier()==3,"Wide spatula reward does not enable tier 3");
        game.inventory.reset(plugins::Kind::spatula);require(game.spatulaTier()==3,"Spatula performance follows appearance instead of ownership");
        game.focusedStall=1;game.select(game.foodHandle(fixture::food("vinegar")));game.select(game.foodHandle(fixture::food("egg")));game.dishServings.fill(0);game.dishFirst={};game.dishStaples={};
        require(game.ingredientWeight(fixture::food("vinegar"))==4 && game.ingredientWeight(fixture::food("egg"))==3 && game.ingredientWeight(fixture::food("beef"))==0,"Focus weights escaped displayed food or use wrong bonuses");
        int procs=0;for(int i=0;i<10000;++i)procs+=game.rollAroma()>0;
        require(procs>3200 && procs<3800 && game.aromaBank==procs*5,"Tier 3 crit rate or cumulative bonus is incorrect");
        fixture::allStaples(game);game.selectedStaples.items={rice,noodles};game.stapleMode=StapleMode::random;
        int riceDrawn=0,noodlesDrawn=0;for(int i=0;i<5000;++i){auto mask=game.nextStaples();riceDrawn+=mask==Staples(rice);noodlesDrawn+=mask==Staples(noodles);require(mask==Staples(rice)||mask==Staples(noodles),"Focused staples escaped selected pool");}
        require(noodlesDrawn>riceDrawn*2,"Missing staple slot does not bias non-rice probability");
        game.portions={};game.portions[fixture::food("chilli")]=24;game.potStaples=Staples(noodles);game.coins=0;
        require(game.advance(Game::Action::heavyToss,5000) && game.lastReward.heavy==25 && game.lastReward.aroma==procs*5 && game.coins==game.lastReward.total(),"Highest heavy tier or saved aroma is lost at settlement");
        require(game.aromaBank==0 && game.lastReward.bonus==20,"Aroma not cleared or new-slot bonus wrong");
        require(game.save(),"New stall save failed");Game restored(game.file);
        require(restored.dishServings==game.dishServings && restored.focusedStall==1 && restored.inventory.ownedIds==game.inventory.ownedIds && restored.dishFirst==game.dishFirst,"Stall snapshots, focus or reward equipment did not persist");
        for(int tier=1;tier<=3;++tier){Game lower(root/(L"lower"+std::to_wstring(tier)));if(tier>=2)fixture::grant(lower,"core:wok/cream");if(tier==3)fixture::grant(lower,"core:wok/aged");
            lower.portions[fixture::food("chilli")]=24;require(lower.advance(Game::Action::heavyToss,5000) && lower.lastReward.tier==tier && lower.lastReward.heavy==heavyRewardCoins[tier],"Heavy reward bypasses unlocked pan tier");}
        std::fill(p.begin(),p.end(),100);require(addOnFee(p).total()==30,"Addon fee exceeds cap");p={};p[fixture::food("scallion")]=1;p[fixture::food("salt")]=1;require(addOnFee(p).quality==0,"Free scallion counted as a paid 10-75 ingredient");
        for(int s=0;s<taste::stallCount;++s)require(!Game(root/L"locked").select(game.registry->gifts[s]),"Locked stall costume can be bought for zero coins");

        {
            Game alternating(root/L"alternating-save");
            alternating.coins=1000;
            require(alternating.buySaucepan() && !alternating.alternateSoup,"Soup alternation must start disabled");
            backkitchen::UI ui;
            alternating.kitchenTab=5;ui.settingsPage=1;
            require(ui.click(alternating,600,565,803,650) && alternating.alternateSoup,"Soup toggle is missing from settings");
            const int chance=alternating.soupChance;
            require(!ui.click(alternating,268,628,803,650) && alternating.soupChance==chance,"Alternation still accepts a probability change");
            alternating.preferDish(taste::dishAt(0,0));
            alternating.potStaples=Staples(rice);
            require(cook(alternating) && alternating.soupWaiting() && alternating.lastDualWasSoup,"Alternation must win over a cross-stall preference");
            alternating.potStaples=Staples(dumpling);
            require(cook(alternating) && !alternating.servedBoiled() && alternating.lastDualWasSoup,"A busy soup pot changed the alternating turn");
            require(alternating.tickSoup(10),"The first soup did not settle");
            alternating.potStaples=Staples(rice);
            require(cook(alternating) && !alternating.servedBoiled() && !alternating.lastDualWasSoup,"A free dual-candidate pot did not alternate to stir-fry");
            alternating.potStaples=Staples(tofu);
            require(cook(alternating) && taste::stallOf(alternating.lastSlot)==2 && !alternating.lastDualWasSoup,"A griddle dish consumed an alternating turn");
            alternating.potStaples=Staples(wonton);
            require(cook(alternating) && alternating.servedBoiled() && !alternating.lastDualWasSoup,"A soup-only dish consumed an alternating turn");
            require(alternating.tickSoup(10) && alternating.save(),"Alternation fixture could not be saved");
            Game restored(alternating.file);
            restored.potStaples=Staples(dumpling);
            require(restored.alternateSoup && cook(restored) && restored.servedBoiled(),"Reload lost the alternating setting or next turn");
        }

        // Soup pot: skins are sold once it exists, and finished wonton dishes wait in order.
        {
            Game pot(root/L"pot.txt");pot.coins=1000;
            require(!pot.ownsSaucepan() && !pot.stapleForSale(wonton) && !pot.buyStaple(wonton),"A wrapper skin is sold without the soup pot");
            require(pot.buySaucepan() && pot.ownsSaucepan() && pot.coins==1000-(*pot.registry)[pot.saucepanHandle()].price,"The soup pot cannot be bought");
            pot.soupRemaining=2.0;
            backkitchen::UI pantry;
            require(pantry.activate(pot,{backkitchen::Kind::staple,wonton}) && pot.ownsStaple(wonton) &&
                    pot.stapleForSale(dumpling),"A busy soup pot blocks buying wonton skins");
            pot.selectedStaples.items={rice,wonton};
            require(pot.stapleAdmitted(wonton) && pot.stapleAdmitted(rice),"A busy soup pot blocks selected wok staples");
            pot.selectedStaples=pot.potStaples=Staples(wonton);
            pot.soupRemaining=0;
            const int slot=taste::dishAt(1,5);
            const int scallion=fixture::food("scallion");
            pot.preferredSlot=slot;
            pot.portions[scallion]=1;
            const auto startingCoins=pot.coins;
            require(cook(pot) && pot.soupWaiting() && pot.potStaples==Staples(wonton),
                    "The second batch of wonton skins did not enter the wok");
            {
                Game emptyWokSave=pot;
                emptyWokSave.file=root/L"old-empty-wok.txt";
                emptyWokSave.potStaples.items.clear();
                emptyWokSave.dirty=true;
                require(emptyWokSave.save(),"Could not write the previous build's empty-wok state");
                Game recovered(emptyWokSave.file);
                require(recovered.potStaples==Staples(wonton) && recovered.soupWaiting() &&
                        recovered.soupPortions[scallion]==1,"The saved empty wok did not resume with wonton skins");
            }
            require(!pot.tickSoup(1.0) && pot.season()==scallion && pot.season()==scallion,
                    "The second wonton batch cannot take toppings");
            for(int i=2;i<12;++i)
                require(pot.season()==scallion,"The queued wonton batch stopped taking toppings");
            require(cook(pot) && pot.queuedSoups()==1 && pot.soupRemaining==2.0 && pot.soupPortions[scallion]==1,
                    "Accepting a second order displaced the first boil");
            require(pot.coins==startingCoins && pot.dishServings[slot]==0,"A pending wonton order paid early");
            require(pot.save(),"Could not save the queued wonton pot");
            Game resumed(pot.file);
            require(resumed.queuedSoups()==1 && !resumed.tickSoup(1.0),"Reload started the next wonton boil too early");
            require(resumed.tickSoup(1.0) && resumed.queuedSoups()==0 && resumed.soupRemaining==Game::soupSeconds &&
                    resumed.dishServings[slot]==1 && resumed.lastPortions[scallion]==1 && resumed.soupPortions[scallion]==12 &&
                    resumed.lastWrapped==0 && resumed.soupWrapped==1 && resumed.soupWrapSize[0]>0.f &&
                    resumed.lastReward.bonus==taste::bonus(slot),"The second wonton order did not start after the first paid");
            const auto firstPayout=resumed.coins;
            require(resumed.save(),"Could not save the automatically started second order");
            Game finished(resumed.file);
            require(finished.tickSoup(Game::soupSeconds) && !finished.soupWaiting() && finished.lastPortions[scallion]==12 &&
                    finished.lastWrapped==1 && finished.lastWrapSize==resumed.soupWrapSize &&
                    finished.dishServings[slot]==2 && finished.lastReward.bonus==0 &&
                    finished.coins==firstPayout+finished.lastReward.total(),"The second order did not settle exactly once");
            require(!finished.tickSoup(Game::soupSeconds) && finished.save(),"The queue paid again after draining");
            require(Game(finished.file).dishServings[slot]==2,"Reopening a drained queue lost a serving");
        }
        for(int kind:{tofu,beefCube}){
            const auto &main=staple(kind);
            Game cooking(root/(main.id=="core:staple/tofu"?L"tofu-cook.txt":L"beef-cook.txt"));
            fixture::grant(cooking,main.id);
            cooking.potStaples=cooking.selectedStaples=Staples(kind);
            cooking.portions[fixture::food("chilli")]=108;
            const auto cookedPieces=[&](const Game &pot){
                int result=0;
                for(int n=0;n<kitchen::grainCount;n+=main.stride)
                    result+=pot.mainCooked({kind,n});
                return result;
            };
            require(main.art.svg && main.cookedArt.svg && cookedPieces(cooking)==0,"A main begins cooked or is missing an art state");
            cooking.advance(Game::Action::key);
            require(cookedPieces(cooking)==0,"Typing cooks a main before the first toss");
            require(!cooking.advance(Game::Action::toss),"The first toss served a full pot");
            const int first=cookedPieces(cooking);
            require(first>0 && first<kitchen::grainCount/main.stride,"The first toss must cook only some pieces");
            require(cooking.save(),"Could not save a partially cooked main");
            Game restored(cooking.file);
            require(cookedPieces(restored)==first,"Partial doneness was lost on reload");
            require(!restored.advance(Game::Action::toss) && cookedPieces(restored)>first,"A second toss did not cook another batch");
            require(cook(restored) && cookedPieces(restored)==0,"Doneness leaked into the next pot");
        }

        // A wrapper pot wraps skins on every toss and never enters the heavy wok.
        {
            Game wrap(root/L"wrap.txt");wrap.coins=1000;wrap.buySaucepan();wrap.buyStaple(dumpling);
            wrap.potStaples=Staples(dumpling);wrap.soupChance=0;
            for(int i=0;i<200;++i){wrap.season();wrap.advance(Game::Action::key);}
            require(wrap.wrapperPot() && wrap.heavyExempt() && wrap.wrapped==0,"A full wrapper pot wrapped skins without a toss");
            const long long before=taste::total(wrap.portions);
            wrap.advance(Game::Action::toss);
            require(wrap.wrapped>0 && wrap.wrapped<Game::wrapperCount && taste::total(wrap.portions)==before,"A toss did not wrap skins or changed the pot");
            for(int i=0;i<6 && wrap.wrapped<Game::wrapperCount;++i)wrap.advance(Game::Action::toss);
            require(wrap.wrapped<=Game::wrapperCount && wrap.wrapSpent<=before,"Wrapping overshot the pot or its skins");
        }
        // Only skins folded during cooking become dumplings or wontons on the plate.
        for(const auto [skin, boiled] : {std::pair{wonton,true}, std::pair{dumpling,true}, std::pair{dumpling,false}})
        for(const int expected : {0,2,Game::wrapperCount}){
            Game skins(root/L"finished-skins.txt",false);
            skins.coins=1000;
            require(skins.buySaucepan() && skins.buyStaple(skin),"Could not unlock the wrapper fixture");
            skins.potStaples=skins.selectedStaples=Staples(skin);
            skins.preferredSlot=taste::dishAt(boiled?1:0,skin==wonton?5:boiled?6:14);
            const int scallion=fixture::food("scallion"),egg=fixture::food("egg");
            if(expected==Game::wrapperCount){
                fixture::grant(skins,"core:wok/cream");
                fixture::grant(skins,"core:wok/aged");
            }
            if(expected){
                skins.portions[egg]=expected==Game::wrapperCount?10:1;
                skins.portions[scallion]=expected*(skins.wrapperLower()+1)-skins.portions[egg];
            }
            const auto added=skins.portions;
            require(!skins.advance(Game::Action::toss) && skins.wrapped==expected,"The first toss folded the wrong number of skins");
            const auto sizes=skins.wrapSize;
            require(cook(skins) && skins.servedBoiled()==boiled,"The wrapper was served by the wrong method");
            if(boiled)
                require(skins.soupWrapped==expected && skins.soupWrapSize==sizes && skins.tickSoup(Game::soupSeconds),
                        "The soup pot changed the count or size of the wrapped pieces");
            require(skins.lastWrapped==expected && skins.lastPortions==added && skins.lastWrapSize==sizes,
                    "Serving changed the actual folded pieces or lost added portions");
            const auto plated=Game::platedWrapSizes(skins.lastWrapped,skins.lastWrapSize);
            for(int i=0;i<Game::wrapperCount;++i)
                require(std::abs(plated[i]-(i<expected?float(skins.wrapperLower()+1)/skins.wrapperUpper():0.f))<.001f,
                        "A wrapper changed its filling or appeared folded on the plate");
            kitchen::ToppingPile live;
            live.restore(added);
            std::array<art::DishItem,art::ricePieces+kitchen::ToppingPile::capacity> items{};
            const auto visible=live.count-kitchen::bottomRow(live.count,kitchen::ToppingPile::rows)*kitchen::ToppingPile::perRow;
            require(art::dishItems(items,added,&live,1,false)==visible &&
                    art::dishItems(items,added,&live,1,true)==art::ricePieces+visible,
                    "Wrapper servings and rice servings show different topping counts");
        }
        require(std::string_view(art::platedSkin(wonton,true))=="core:prop/wonton" &&
                std::string_view(art::platedSkin(dumpling,true))=="core:prop/boiled-dumplings" &&
                std::string_view(art::platedSkin(dumpling,false))=="core:prop/pan-fried-dumplings" &&
                std::string_view(art::platedSkin(dumpling,false,10))=="core:prop/egg-dumpling-pan-fried",
                "A wrapper dish picks the wrong art family");
        {
            const art::WrapperPlane flat(0.f,.55f), banked(0.f,.55f,.5f);
            const auto front=flat(0.f,10.f), side=banked(10.f,0.f);
            require(front.X==0.f && std::abs(front.Y-5.5f)<.001f &&
                    std::abs(std::hypot(side.X,side.Y)-10.f)<.001f && side.Y>4.f,
                    "A wrapper does not follow the depth and bank of its supporting plane");
            Game frying(root/L"wrapper-fry.txt",false);
            frying.coins=1000;
            fixture::grant(frying,"core:staple/dumpling-wrapper");
            frying.potStaples=Staples(dumpling);
            auto fry=art::wrapperFryProgress(frying);
            require(fry==0.f,"A fresh wrapper starts out browned");
            frying.tosses=1;
            fry=art::wrapperFryProgress(frying);
            require(fry>0.f && fry<1.f,"An early toss skips gradual browning");
            frying.tosses=Game::minimumTosses;
            require(art::wrapperFryProgress(frying)==1.f && frying.buySaucepan(),
                    "A finished fried wrapper did not brown or could not start a soup fixture");
            frying.preferredSlot=taste::dishAt(1,6);
            require(art::wrapperFryProgress(frying)==0.f,"A wrapper destined for soup browns in the wok");
        }
        {
            const art::WrapperServingMotion landing{.08f};
            const art::WrapperServingMotion settled{.76f};
            const art::WrapperServingMotion simmer{-1.f,.35f};
            require(std::abs(landing.offset(0,false))>std::abs(landing.offset(0,true)) &&
                    landing.offset(0,false)!=landing.offset(2,false),
                    "The soup serving has no independent surface and submerged motion");
            require(settled.offset(2,false)==0.f && simmer.offset(0,false)!=simmer.offset(2,false),
                    "The bowl must settle and the saucepan must simmer piece by piece");
        }
        require(art::wrapperSoupSurfaceCount(0)==0 && art::wrapperSoupSurfaceCount(1)==1 &&
                art::wrapperSoupSurfaceCount(4)==3 && art::wrapperSoupSurfaceCount(108)==87 &&
                art::wrapperSoupSurfaceCount(216)==173,"Wrapper soup does not build a surface pile from the added toppings");

        backkitchen::UI ui;game.kitchenTab=4;
        game.stallPage=0;ui.key(game,VK_LEFT,650);require(game.stallPage==3 && game.kitchenTab==4,"Stall keyboard navigation changed main tab");
        ui.flipStall(game,1);require(game.stallPage==0,"Stall pages do not wrap");
        backkitchen::Raster raster;require(raster.resize(803,650),"UI raster allocation failed");backkitchen::PageCache cache;
        for(int s=0;s<taste::stallCount;++s){game.stallPage=s;require(cache.draw(raster.dc,ui,game,803,650,1,0),"Stall page rendering failed");}
        auto builds=cache.builds;game.dishServings[0]++;require(cache.draw(raster.dc,ui,game,803,650,1,0) && cache.builds==builds+1,"Stall cache ignores discovery changes");
        Game guide(root/L"guide");guide.coins=0;ui.guideStall(guide,1);require(guide.kitchenTab==1 && ui.focus>=0,"Buy guide does not navigate to seasoning");
        fixture::grant(guide,"core:ingredient/vinegar");guide.kitchenTab=4;ui.guideStall(guide,1);require(guide.displayed(fixture::food("vinegar")),"One-click stall placement fails");
        for(const auto& entry:std::filesystem::directory_iterator(root))std::filesystem::remove(entry.path());std::filesystem::remove(root);
        std::puts("37-slot stall rules, soup-pot gate, wrapper wrapping, legacy mapping, snapshots, pan capacity, permanent upgrades, crits, stall UI and reward totals passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
