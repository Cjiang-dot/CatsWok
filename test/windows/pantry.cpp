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
        const auto blackMesh=fixture::handle("core:character/black-cat-mesh");
        auto black=std::find_if(cats.begin(),cats.end(),[&](auto e){return e.kind==backkitchen::Kind::item && e.id==int(blackMesh);});
        require(black!=cats.end() && ui.activate(shop,*black) && shop.inventory.wearing(blackMesh),"Equip the mesh black cat");
        for(int group=0;group<4;++group){
            ui.wardrobe=group;
            const auto items=ui.entries(shop);
            require(!items.empty(),"An equipment shelf is empty");
            for(auto entry:items){
                if(entry.kind==backkitchen::Kind::base)
                    require(group==int(plugins::Kind::hat),"A legacy default is visible in a mesh shelf");
                else {
                    // The santa hat is the one shelf entry drawn from its own SVG: only its
                    // droop is skinned, the cone and the band stay artwork. Every other entry
                    // has to be a mesh, so a stray legacy asset still fails here.
                    const auto &item=(*shop.registry)[backkitchen::UI::handle(shop,entry)];
                    require(bool(item.mesh)||item.style==plugins::Style::santa,
                            "A legacy SVG is visible in the wardrobe");
                }
            }
            if(group==int(plugins::Kind::hat))
                require(items.front().kind==backkitchen::Kind::base,"The no-hat choice is absent");
        }
        ui.wardrobe=int(plugins::Kind::wok);
        const auto legacyIron=fixture::handle("core:wok/iron");
        require(shop.inventory.wearing(legacyIron),"Browsing changed the equipped legacy wok");
        const auto creamMesh=fixture::handle("core:wok/cream-mesh"),cream=fixture::handle("core:wok/cream");
        const auto woks=ui.entries(shop);
        auto creamCard=std::find_if(woks.begin(),woks.end(),[&](auto e){return e.id==int(creamMesh);});
        require(creamCard!=woks.end(),"The purchasable mesh wok is absent");
        const auto offer=ui.card(shop,int(creamCard-woks.begin()),820);
        const auto beforeWok=shop.coins;
        require(!ui.click(shop,offer.X+20,offer.Y+20,820,650) && shop.coins==beforeWok,"Clicking a locked card bought a wok");
        require(ui.click(shop,offer.X+offer.Width-60,offer.Y+offer.Height-20,820,650) &&
                shop.inventory.wearing(creamMesh) && shop.inventory.owned[cream] && shop.panTier()==2 &&
                shop.coins==beforeWok-(*shop.registry)[cream].price,"The mesh card did not buy and equip the tier-two wok");
        const auto agedMesh=fixture::handle("core:wok/aged-mesh");
        const backkitchen::Entry agedCard{backkitchen::Kind::item,int(agedMesh)};
        require(ui.activate(shop,agedCard) && shop.kitchenTab==4 && shop.stallPage==2 &&
                !shop.inventory.wearing(agedMesh),"The mesh card bypassed the tier-three wok gift");
        fixture::grant(shop,"core:wok/aged");
        ui.setTab(shop,3);ui.wardrobe=int(plugins::Kind::wok);
        require(ui.activate(shop,agedCard) && shop.inventory.wearing(agedMesh) && shop.panTier()==3 &&
                shop.coins==beforeWok-(*shop.registry)[cream].price,"The earned wok mesh was not equipped for free");
        fixture::showAll(shop);
        {
            ui.setTab(shop,1);
            const auto seasoning=ui.entries(shop).front();
            const auto first=ui.card(shop,0,820);
            {
                const auto listing=ui.entries(shop);
                const auto secondRow=ui.card(shop,2,820),fourthRow=ui.card(shop,6,820);
                const float x=first.X+18,y=first.Y+20;
                const auto shown=shop.inventory.shownIds;
                require(ui.pointerDown(shop,x,y,820,650,.1),
                        "An owned tray cannot start a sweep");
                ui.pointerMove(shop,x,secondRow.Y+20,820,650,.2);
                require(!ui.tickTrayHold(shop,.75) && !ui.trayBatch &&
                        ui.pointerUp(shop,x,secondRow.Y+20,820,650,.8),
                        "Movement before the threshold activates a sweep");
                require(ui.pointerDown(shop,x,y,820,650,1.) &&
                        ui.pointerMove(shop,x,fourthRow.Y+20,820,650,1.6) && ui.traySelection.size()==4,
                        "A fast held sweep skips intervening trays");
                for(int i:{0,2,4,6})
                    require(ui.traySelection.count(ingredient(listing[i].id).id),"A swept card was left out");
                require(!ui.pointerMove(shop,x,fourthRow.Y+25,820,650,1.62) &&
                        ui.traySelection.size()==4,"Moving inside a card toggles it twice");
                const auto thirdRow=ui.card(shop,4,820);
                require(ui.pointerMove(shop,x,thirdRow.Y+20,820,650,1.65) &&
                        !ui.traySelection.count(ingredient(listing[4].id).id),"Re-entering a card did not deselect it");
                require(ui.pointerUp(shop,x,thirdRow.Y+20,820,650,1.7) &&
                        !ui.sweepingTrays && ui.traySelection.size()==3 && shop.inventory.shownIds==shown,
                        "Release must keep the selection without changing which trays are shown");
                require(ui.exitTrayMode(shop),"Could not exit batch selection");
            }
            require(ui.pointerDown(shop,first.X+18,first.Y+20,820,650,2.0),"Owned tray cannot start a hold");
            require(!ui.tickTrayHold(shop,2.40) && !ui.trayBatch,"A short press starts batch mode");
            require(ui.tickTrayHold(shop,2.51) && ui.trayBatch,"A held tray cannot start batch mode");
            require(ui.pointerUp(shop,first.X+18,first.Y+20,820,650,2.53) && shop.displayed(seasoning.id),"Release switches the held tray instead of selecting it");
            ui.setTab(shop,2);
            const auto food=ui.entries(shop).front();
            const auto second=ui.card(shop,0,820);
            ui.click(shop,second.X+20,second.Y+20,820,650);
            require(ui.traySelection.size()==2,"Selection does not span seasoning and ingredient tabs");
            const auto money=shop.coins;
            const auto hide=backkitchen::UI::trayBatchButton(1,820,650);
            require(ui.click(shop,hide.X+10,hide.Y+10,820,650) && !ui.trayBatch && !shop.displayed(seasoning.id) &&
                    !shop.displayed(food.id) && shop.coins==money,"Batch hide does not atomically update both shelves");
            require(ui.pointerDown(shop,second.X+18,second.Y+20,820,650,2.0) && ui.tickTrayHold(shop,2.6),
                    "A put-away tray cannot begin a batch selection");
            ui.pointerUp(shop,second.X+18,second.Y+20,820,650,2.7);
            ui.setTab(shop,1);
            ui.click(shop,first.X+19,first.Y+20,820,650);
            const auto show=backkitchen::UI::trayBatchButton(0,820,650);
            require(ui.click(shop,show.X+10,show.Y+10,820,650) && shop.displayed(food.id) && shop.displayed(seasoning.id) &&
                    shop.coins==money,"Batch show failed to restore both trays for free");
            ui.openTrayEditor(shop);
            const art::TrayLayout original(shop);
            const int id=original.order.back();
            const auto board=backkitchen::UI::trayBoard(original,820,shop);
            const auto center=original.trays[id].center;
            const float x=board.x+center.x*board.scale,y=board.y+center.y*board.scale;
            require(ui.pointerDown(shop,x,y,820,650,2.0) && ui.selectedTrays==std::set<int>{id},"Editor misses the frontmost tray");
            const float halfX=x+art::trayStepX*board.scale*.4f;
            require(ui.pointerMove(shop,halfX,y,820,650,2.05) && ui.dragMoves.empty() &&
                    ui.dragResidual.x>art::trayStepX*.2f && !ui.pointerMove(shop,halfX,y,820,650,2.06),
                    "A sub-cell drag neither follows the pointer nor requests a repaint");
            {
                Gdiplus::Bitmap image(820,650,PixelFormat32bppPARGB);
                Gdiplus::Graphics graph(&image);
                graph.ScaleTransform(1.4f,1.4f);
                ui.paintTrayOverlay(graph,shop,820,650);
                graph.Flush(Gdiplus::FlushIntentionSync);
                require(graph.GetLastStatus()==Gdiplus::Ok,"The live tray overlay cannot render");
            }
            bool moved=false;
            for(int dx:{-4,4,-2,2}){
                auto target=original.positions[id];target.gx+=dx;target.gy-=dx;
                const float end=x+dx*2*art::trayStepX*board.scale;
                if(!backkitchen::inside(board.rect,end,y)||!original.canMove(id,target))continue;
                const bool dryOrPaste=!isWet(id)||ingredient(id).wet!=plugins::Wet::liquid;
                ui.trayDragStep=3u-(std::uint32_t(id)%4u);
                require(ui.pointerMove(shop,end,y,820,650,2.1) && ui.dragValid,"Valid drag is rejected");
                require(ui.traySettles.count(id)==size_t(dryOrPaste),"Valid drag does not animate the selected solid tray");
                require(ui.pointerUp(shop,end,y,820,650,2.2) && art::TrayLayout(shop).positions[id]==target,"Drag does not retain its final position");
                if(dryOrPaste){
                    const auto& settle=ui.traySettles.at(id);
                    require(settle.lift(2.1,3,23,24,2)<-2.f && settle.lift(2.1,0,1,24,2)==0.f,
                            "The loose piece does not move independently of the bottom of the pile");
                    const auto frame=ui.traySettleFrame;
                    require(ui.tickTrayEffects(shop,2.25) && ui.traySettles.count(id) &&
                            ui.traySettleFrame!=frame,"The tray animation stops when the player releases the pointer");
                    require(ui.tickTrayEffects(shop,2.6) && ui.traySettles.empty() &&
                            !ui.tickTrayEffects(shop,2.7),"Settled ingredients keep requesting frames");
                }
                moved=true;break;
            }
            require(moved,"Could not find an open drop position");
            const art::TrayLayout afterSingle(shop);
            const auto groupBoard=backkitchen::UI::trayBoard(afterSingle,820,shop);
            const auto centerNow=afterSingle.trays[id].center;
            const float groupX=groupBoard.x+centerNow.x*groupBoard.scale,groupY=groupBoard.y+centerNow.y*groupBoard.scale;
            int secondTray=-1;
            float secondX=0,secondY=0;
            for(int other:afterSingle.order){
                const auto point=afterSingle.trays[other].center;
                if(other!=id && afterSingle.hit(point)==other){
                    secondTray=other;secondX=groupBoard.x+point.x*groupBoard.scale;secondY=groupBoard.y+point.y*groupBoard.scale;break;
                }
            }
            require(secondTray>=0 && ui.trayRightClick(shop,secondX,secondY,820,650) && ui.selectedTrays.size()==2,"Right click did not add a tray to the layout selection");
            require(ui.trayRightClick(shop,secondX,secondY,820,650) && ui.selectedTrays.size()==1,"Right click did not deselect the tray");
            require(ui.trayRightClick(shop,secondX,secondY,820,650),"Could not reselect the second tray");
            require(ui.pointerDown(shop,groupX,groupY,820,650,3.0) && ui.selectedTrays.size()==2,"Left drag of an existing selection replaced the group");
            const auto blocked=afterSingle.positions[secondTray];
            require(!afterSingle.canMove({{id,blocked},{secondTray,blocked}}),"A group move can put two trays in the same space");
            bool movedGroup=false;
            for(int dx:{-3,3,-2,2,-1,1})for(int dy:{0,-1,1,-2,2}){
                if(movedGroup)break;
                art::TrayMoves moves;
                for(int selected:ui.selectedTrays){auto p=afterSingle.positions[selected];p.gx+=dx;p.gy+=dy;moves.emplace(selected,p);}
                const float endX=groupX+(dx-dy)*art::trayStepX*groupBoard.scale;
                const float endY=groupY+(dx+dy)*art::trayStepY*groupBoard.scale;
                if(!backkitchen::inside(groupBoard.rect,endX,endY)||!afterSingle.canMove(moves))continue;
                require(ui.pointerMove(shop,endX,endY,820,650,3.1) && ui.dragValid,"Legal group drag was rejected");
                require(ui.pointerUp(shop,endX,endY,820,650,3.2),"Group drag did not consume the release");
                const art::TrayLayout afterGroup(shop);
                for(const auto& [id,p]:moves)require(afterGroup.positions[id]==p,"Group drag lost a tray or changed its offset");
                movedGroup=true;
            }
            require(movedGroup,"Could not find an open position for the group");
            const auto reset=backkitchen::UI::trayTools(3,820);
            require(ui.click(shop,reset.X+7,reset.Y+7,820,650) && shop.inventory.trayPositions.empty(),"Restore defaults leaves custom tray positions");
            require(ui.exitTrayMode(shop),"Layout editor cannot exit independently of the shop");
        }
        const auto scene=art::sceneLayout(shop);
        const art::TrayLayout layout(shop);
        require(scene.width>384 && scene.width<1600,"Expanded trays shrink the scene or exceed the intended desktop footprint");
        for(int id=0;id<ingredientCount();++id){
            const auto& p=layout.trays[id];
            for(const auto& face:art::trayFaces(layout.positions[id]))for(const auto& corner:face){
                const float x=scene.offsetX+art::faceX+(corner.x-art::faceX)*.92f;
                require(x>=0 && x<=scene.width,"Displayed tray is clipped by the pet canvas");
            }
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
