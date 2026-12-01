#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/art.h"
#include "scene/kitchen_ui.h"
#include <cstdio>
#include <fstream>
#include <cstdlib>

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
int main(){
    Gdiplus::GdiplusStartupInput startup;ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        auto root=std::filesystem::temp_directory_path()/L"CatKitchen-pantry-check";
        std::filesystem::create_directories(root);
        auto file=root/(std::to_wstring(GetCurrentProcessId())+L".txt");
        ItemMask seen=0;for(const auto& item:catalog){require(!(seen&item.mask),"Catalog ownership masks overlap");seen|=item.mask;}
        {
            std::ofstream old(file);
            old<<"coins 1234\nowned "<<(ingredientBit(scallion)|ingredientBit(soy)|fishHood)
               <<"\nequipped "<<(ingredientBit(scallion)|fishHood)
               <<"\npot 0 1 2 3 4 5 6 7 8\nentry 12 3 0 6 0 0 2 0 3 4\n"
                 "progress 67\nheavyTiming 2\nheavyWorked 1200\nheavyTarget 5000\nheavyQualified 1\n";
        }
        Game legacy(file);
        require(legacy.coins==1234 && legacy.progress==67 && legacy.portions[sausage]==8 &&
                legacy.servings[12]==3 && legacy.firstRecipe[12][egg]==6 && legacy.heavyWorked==1200,
                "Legacy save records were consumed as extra ingredient columns");
        for(int i=8;i<ingredientCount;++i)require(legacy.portions[i]==0,"Legacy save invents new ingredient portions");
        require(legacy.select(catalog[offal]) && legacy.displayed(offal),"A new ingredient cannot be purchased");
        legacy.portions[garlic]=17;legacy.ownedStaples|=stapleBit(riceCake);legacy.selectedStaples=1|stapleBit(riceCake);legacy.stapleMode=StapleMode::mixed;
        legacy.targetRecipe=21;legacy.kitchenTab=4;legacy.dirty=true;
        require(legacy.save(),"Expanded save cannot be written");
        Game loaded(file);
        require(loaded.displayed(offal) && loaded.coins==1124 && loaded.portions[garlic]==17 &&
                loaded.selectedStaples==legacy.selectedStaples && loaded.stapleMode==StapleMode::mixed &&
                loaded.targetRecipe==21 && loaded.kitchenTab==4 && (loaded.owned&fishHood),
                "Expanded save loses high ownership bits, staple selection or preferences");
        require(loaded.servings[12]==3 && loaded.firstRecipe[12][egg]==6,"Save migration loses the existing album");

        Game order(root/L"ordered-never-save.txt");
        order.coins=150;require(order.buyStaple(instantNoodles),"The ordered fixture cannot unlock noodles");
        require(!order.toggleStaple(rice),"The last staple can be unchecked");
        require(order.toggleStaple(instantNoodles) && order.potStaples==1,"Changing staple selection alters the current pot");
        for(unsigned expected:{stapleBit(instantNoodles),1u,stapleBit(instantNoodles)}){
            require(order.advance(Game::Action::heavyToss),"Order fixture cannot serve");
            require(order.potStaples==expected,"Ordered staples skip or repeat the wrong selection");
        }
        Game random(root/L"random-never-save.txt");random.random.seed(72);
        random.ownedStaples=allStaples;
        random.selectedStaples=1|stapleBit(instantNoodles)|stapleBit(riceCake);
        random.stapleMode=StapleMode::random;random.focusedRegion=1;
        std::array<int,stapleCount> drawn{};
        for(int i=0;i<600;++i){const auto mask=random.nextStaples();require((mask&random.selectedStaples)==mask,"Random staple escapes selected range");++drawn[singleStaple(mask)];}
        require(drawn[instantNoodles]>drawn[rice]*1.7 && drawn[rice]>20 && drawn[riceCake]>20,"Recipe preference does not bias probability while preserving alternatives");
        int recognised[2]={};
        for(int preference=0;preference<2;++preference){
            Game trial(root/L"probability-never-save.txt");trial.random.seed(84);trial.focusedRegion=preference?2:-1;trial.owned|=agedWok;
            for(int i=0;i<ingredientCount;++i)trial.equipped|=ingredientBit(i);
            for(int pot=0;pot<20;++pot){
                for(int key=0;key<400;++key)trial.season();
                recognised[preference]+=taste::choose(trial.portions,stapleBit(wideNoodles),false,-1,trial.regionServings)/7==2;trial.portions={};trial.blend=0;
            }
        }
        require(recognised[1]>recognised[0]+8,"Recipe preference fails to make a signature dish more likely with a full pantry");
        for(unsigned mask=1;mask<=allStaples;++mask){
            std::array<int,stapleCount> count{},visible{};
            for(int i=0;i<kitchen::grainCount;++i){auto p=staplePart(mask,i);require(mask&stapleBit(p.kind),"Mixed pot contains an unselected staple");++count[p.kind];visible[p.kind]+=stapleVisible(p);}
            int low=1000,high=0;
            for(int i=0;i<stapleCount;++i)if(mask&stapleBit(i)){low=std::min(low,count[i]);high=std::max(high,count[i]);require(visible[i]>0,"A mixed staple disappears due to sprite stride");}
            require(high-low<=1 && std::accumulate(count.begin(),count.end(),0)==kitchen::grainCount,"Mixed selection multiplies or unevenly divides the base portion");
        }
        order.ownedStaples=order.selectedStaples=allStaples;order.stapleMode=StapleMode::mixed;
        require(order.nextStaples()==allStaples,"Mixed cooking does not include all selected staples");

        for(int i=13;i<=23;++i){
            const auto sample=recipeSample(i);
            require(dishFor(sample,recipeStaples(i))==i,"A supplied signature recipe is not recognised");
            const unsigned wrong=stapleBit((recipes[i].staple+1)%stapleCount);
            require(dishFor(sample,wrong)!=i,"Recipe recognition ignores the main staple");
        }
        auto crab=recipeSample(21);crab[swimmingCrab]=crab[hairyCrab];crab[hairyCrab]=0;
        require(dishFor(crab,stapleBit(riceCake))==21,"Crab block alternative is not recognised");
        auto eggCake=recipeSample(23);eggCake[scallion]=eggCake[chineseChive];eggCake[chineseChive]=0;
        require(dishFor(eggCake,stapleBit(pancake))==23,"Scallion alternative in egg pancake is not recognised");

        Game shop(root/L"shop-never-save.txt");shop.coins=10000;backkitchen::UI ui;
        ui.setTab(shop,1);auto entries=ui.entries(shop);int index=-1;
        for(int i=0;i<int(entries.size());++i)if(entries[i].id==garlic)index=i;
        require(index>=0,"Garlic is absent from the seasoning tab");
        ui.scroll=int(index/2*ui.rowHeight(shop));ui.constrain(shop,650);
        auto rect=ui.card(shop,index,820);const auto coins=shop.coins;
        require(ui.click(shop,rect.X+rect.Width-60,rect.Y+rect.Height-20,820,650) && shop.displayed(garlic) &&
                shop.coins==coins-catalog[garlic].price,"Purchase button does not buy and display its ingredient");
        ui.click(shop,rect.X+rect.Width-23,rect.Y+20,820,650);
        require(shop.favorite==garlic,"Ingredient star cannot set the preferred ingredient");
        ui.click(shop,rect.X+20,rect.Y+22,820,650);
        require(!shop.displayed(garlic) && shop.favorite==-1,"Checkbox does not unload the ingredient");
        ui.click(shop,rect.X+20,rect.Y+22,820,650);
        require(shop.displayed(garlic) && shop.coins==coins-catalog[garlic].price,"Re-equipping an owned ingredient charges again");
        ui.setTab(shop,4);require(ui.maximum(shop,650)==0,"Seven-bowl regional wall must fit without vertical scrolling");
        ui.flipRegion(shop,1);require(shop.regionPage==1 && shop.kitchenTab==4,"Regional album did not turn its page");
        ui.key(shop,VK_RIGHT,650);require(shop.regionPage==2 && shop.kitchenTab==4,"Album arrow key changed the main tab");
        ui.setTab(shop,3);ui.wardrobe=0;
        auto cats=ui.entries(shop);require(cats.size()==2,"Cat wardrobe lacks a default or purchased option");
        require(ui.activate(shop,cats[1]) && (shop.equipped&orangeCat),"Cat wardrobe cannot equip the new cat");
        ui.activate(shop,cats[0]);require(!(shop.equipped&orangeCat) && (shop.owned&orangeCat),"Default cat loses the purchased skin");

        for(const auto& item:catalog)shop.owned|=item.mask;
        shop.equipped=shop.owned;
        const auto scene=art::sceneLayout(shop);
        const art::TrayLayout layout(shop.equipped);
        require(scene.width>384 && scene.width<1600,"Expanded trays shrink the scene or exceed the intended desktop footprint");
        for(int id=0;id<ingredientCount;++id){
            const auto& p=layout.trays[id];
            const float x=scene.offsetX+art::faceX+(p.center.x-art::faceX)*.92f;
            require(x-28*p.scale*.92f>=0 && x+28*p.scale*.92f<=scene.width,"Displayed tray is clipped by the pet canvas");
            require(isSeasoning(id)?p.center.x<190:p.center.x>190,"Seasoning and food trays are on the wrong side");
        }
        for(int tab=0;tab<5;++tab){
            ui.setTab(shop,tab);Gdiplus::Bitmap image(820,650,PixelFormat32bppARGB);
            Gdiplus::Graphics graph(&image);ui.paint(graph,shop,820,650);
            require(graph.GetLastStatus()==Gdiplus::Ok,"A kitchen tab fails to render");
        }
        std::filesystem::remove(file);
        std::puts("Legacy save, 64-bit ownership, staple modes, all 11 recipes, pantry UI and tray bounds passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
