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
#include "../fixture_content.h"

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
int main(){
    Gdiplus::GdiplusStartupInput startup;ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token,&startup,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        auto root=std::filesystem::temp_directory_path()/L"CatKitchen-pantry-check";
        std::filesystem::create_directories(root);
        auto file=root/(std::to_wstring(GetCurrentProcessId())+L".txt");
        Game initial(file);initial.coins=1234;
        require(initial.select(initial.foodHandle(fixture::food("offal"))) && initial.displayed(fixture::food("offal")),"Ingredient purchase");
        initial.portions[fixture::food("garlic")]=17;fixture::grant(initial,"core:staple/rice-cake");
        initial.selectedStaples.items={fixture::base("rice"),fixture::base("rice-cake")};initial.stapleMode=StapleMode::random;
        initial.preferDish(21);initial.kitchenTab=4;initial.dishServings[12]=3;initial.dishFirst[12][fixture::food("egg")]=6;
        require(initial.save(),"Save pantry");
        Game loaded(file);
        require(loaded.displayed(fixture::food("offal")) && loaded.coins==1124 && loaded.portions[fixture::food("garlic")]==17 &&
                loaded.selectedStaples==initial.selectedStaples && loaded.stapleMode==StapleMode::random &&
                loaded.preferredSlot==21 && loaded.kitchenTab==4,"Pantry round trip");
        require(loaded.dishServings[12]==3 && loaded.dishFirst[12][fixture::food("egg")]==6,"Album round trip");

        Game order(root/L"ordered-never-save.txt");
        order.coins=150;require(order.buyStaple(fixture::base("instant-noodles")),"The ordered fixture cannot unlock noodles");
        require(!order.toggleStaple(fixture::base("rice")),"The last staple can be unchecked");
        require(order.toggleStaple(fixture::base("instant-noodles")) && order.potStaples==Staples(fixture::base("rice")),"Changing staple selection alters the current pot");
        for(int expected:{fixture::base("instant-noodles"),fixture::base("rice"),fixture::base("instant-noodles")}){
            require(order.advance(Game::Action::heavyToss),"Order fixture cannot serve");
            require(order.potStaples==Staples(expected),"Ordered staples skip or repeat the wrong selection");
        }
        Game random(root/L"random-never-save.txt");random.random.seed(72);
        fixture::allStaples(random);random.selectedStaples.items={fixture::base("rice"),fixture::base("instant-noodles"),fixture::base("rice-cake")};
        random.stapleMode=StapleMode::random;random.focusedStall=1;
        std::vector<int> drawn(stapleCount());
        for(int i=0;i<600;++i){const auto mask=random.nextStaples();require(random.selectedStaples.contains(singleStaple(mask)),"Random staple escapes selected range");++drawn[singleStaple(mask)];}
        require(drawn[fixture::base("instant-noodles")]>drawn[fixture::base("rice")]*1.7 && drawn[fixture::base("rice")]>20 && drawn[fixture::base("rice-cake")]>20,"Recipe preference does not bias probability while preserving alternatives");
        int recognised[2]={};
        for(int preference=0;preference<2;++preference){
            Game trial(root/L"probability-never-save.txt");trial.random.seed(84);trial.focusedStall=preference?1:-1;fixture::grant(trial,"core:wok/aged");
            fixture::showAll(trial);trial.coins=1000;require(trial.buySaucepan(),"The probability fixture cannot buy its soup pot");
            for(int pot=0;pot<20;++pot){
                for(int key=0;key<400;++key)trial.season();
                recognised[preference]+=taste::stallOf(taste::choose(trial.portions,Staples(fixture::base("wide-noodle")),false,trial.focusedStall,trial.dishServings,-1,true,false))==1;trial.portions={};trial.blend=0;
            }
        }
        require(recognised[1]>recognised[0]+8,"Focused dishes remain rare");
        Game shop(root/L"shop-never-save.txt");shop.coins=10000;backkitchen::UI ui;
        ui.setTab(shop,1);auto entries=ui.entries(shop);int index=-1;
        for(int i=0;i<int(entries.size());++i)if(entries[i].id==fixture::food("garlic"))index=i;
        require(index>=0,"Garlic is absent from the seasoning tab");
        ui.scroll=int(index/2*ui.rowHeight(shop));ui.constrain(shop,650);
        auto rect=ui.card(shop,index,820);const auto coins=shop.coins;
        require(ui.click(shop,rect.X+rect.Width-60,rect.Y+rect.Height-20,820,650) && shop.displayed(fixture::food("garlic")) &&
                shop.coins==coins-ingredient(fixture::food("garlic")).price,"Purchase button does not buy and display its ingredient");
        ui.click(shop,rect.X+rect.Width-23,rect.Y+20,820,650);
        require(shop.favorite==fixture::food("garlic"),"Ingredient star cannot set the preferred ingredient");
        ui.click(shop,rect.X+20,rect.Y+22,820,650);
        require(!shop.displayed(fixture::food("garlic")) && shop.favorite==-1,"Checkbox does not unload the ingredient");
        ui.click(shop,rect.X+20,rect.Y+22,820,650);
        require(shop.displayed(fixture::food("garlic")) && shop.coins==coins-ingredient(fixture::food("garlic")).price,"Re-equipping an owned ingredient charges again");
        ui.setTab(shop,4);require(ui.maximum(shop,650)==int(backkitchen::UI::stallContentHeight(0)-602.f),"The fifteen-slot stir-fry wall must scroll to its last row");
        ui.flipStall(shop,1);require(shop.stallPage==1 && shop.kitchenTab==4 && ui.maximum(shop,650)==0,"An eight-slot stall page must still fit without scrolling");
        ui.key(shop,VK_RIGHT,650);require(shop.stallPage==2 && shop.kitchenTab==4,"Album arrow key changed the main tab");
        ui.setTab(shop,3);ui.wardrobe=0;
        auto cats=ui.entries(shop);
        const auto orange=fixture::handle("p:9567d56f144e/orange-white-cat:character/orange-white-cat");
        auto cat=std::find_if(cats.begin(),cats.end(),[&](auto e){return e.kind==backkitchen::Kind::item && e.id==int(orange);});
        require(cat!=cats.end() && ui.activate(shop,*cat) && shop.inventory.wearing(orange),"Equip orange cat");
        ui.activate(shop,cats.front());require(!shop.inventory.wearing(orange) && shop.inventory.owned[orange],"Restore default cat");
        fixture::showAll(shop);
        const auto scene=art::sceneLayout(shop);
        const art::TrayLayout layout(shop);
        require(scene.width>384 && scene.width<1600,"Expanded trays shrink the scene or exceed the intended desktop footprint");
        for(int id=0;id<ingredientCount();++id){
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
        std::puts("Inventory, staple modes, recipe bias, pantry UI and tray bounds passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
