#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/pet_view.h"
#include <cstdio>
#include <cstdlib>
#include "../fixture_content.h"

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
int main(){
    using Action=kitchen::CatPose::IdleAction;
    kitchen::CatPose pose;unsigned seen=0;
    for(int frame=0;frame<89*120;++frame){
        const double now=(frame+1)/120.;pose.step(1.f/120,now,0,0,0,false);
        if(pose.idleAction!=Action::none && pose.idleWeight>.5f)seen|=1u<<int(pose.idleAction);
        require(pose.sleepy<.001f,"The cat falls asleep before the extended idle period");
    }
    require(seen==30,"Idle playback does not include both tray pokes, wok and spatula inspection");
    for(int frame=89*120;frame<112*120;++frame)pose.step(1.f/120,(frame+1)/120.,0,0,0,false);
    require(pose.sleepy>.95f && pose.idleWeight==0,"The cat never sleeps or keeps working in its sleep");
    pose.step(1.f/120,113,113,0,0,false);
    require(pose.idleAction==Action::none && pose.idleWeight==0,"User activity does not interrupt the idle gesture");
    for(int frame=0;frame<60;++frame)pose.step(1.f/120,113+frame/120.,113,0,0,false);
    require(pose.sleepy<.01f,"The cat does not wake promptly after player activity");
    kitchen::CatPose empty;empty.idleSides=0;
    for(int frame=0;frame<75*60;++frame){empty.step(1.f/60,(frame+1)/60.,0,0,0,false);
        require(empty.idleAction!=Action::pokeLeft && empty.idleAction!=Action::pokeRight,"The cat pokes an unequipped ingredient box");}
    kitchen::CatPose busy;busy.idleAllowed=false;
    for(int frame=0;frame<25*60;++frame){busy.step(1.f/60,(frame+1)/60.,0,0,0,false);require(busy.idleWeight==0,"Heavy-pot playback starts an idle gesture");}

    Gdiplus::GdiplusStartupInput input;ULONG_PTR token;Gdiplus::GdiplusStartup(&token,&input,nullptr);
    {
        Game game(std::filesystem::temp_directory_path()/(L"CatKitchen-idle-layout-never-save-"+std::to_wstring(GetCurrentProcessId())+L".txt"));
        art::PetWindowLayout firstWindow, secondWindow;
        kitchen::Motion rest(42), extended(42);
        extended.cat.lean.value = -200;
        extended.cat.nod.value = -100;
        const auto expanded = firstWindow.update(game, extended);
        const auto retained = firstWindow.update(game, rest);
        const auto separate = secondWindow.update(game, rest);
        require(expanded.offsetX > 0 && expanded.offsetY > 0 &&
                retained.offsetX == expanded.offsetX && retained.offsetY == expanded.offsetY,
                "A window lost its extended character framing between poses");
        require(separate.offsetX == 0 && separate.offsetY == 0,
                "A second window inherited the first window's character framing");
        const auto otherSkin = character::active();
        const auto switched = firstWindow.update(game, rest, otherSkin);
        require(switched.width == separate.width && switched.height == separate.height,
                "Switching character retained the previous character's bounds");

        fixture::showAll(game);
        game.coins=1000;
        require(game.buySaucepan(),"Could not buy the soup pot for the layout check");
        const auto scene=art::sceneLayout(game);
        const art::PetViewport viewport{scene, float(scene.width)*.8f, float(scene.height)*1.2f};
        require(viewport.ingredientAt(game,-1,20)==-1 && viewport.ingredientAt(game,20,viewport.height)==-1,
                "A pointer outside the pet window selected a tray");
        const auto gaze=viewport.gaze((art::faceX+scene.offsetX)*.8f,art::eyeY*1.2f);
        require(gaze.length()<.001f,"Window scaling displaced the pet's eye line");
        const art::TrayLayout layout(game);
        require(scene.width<865 && scene.height>=420 && scene.height<480,"Tray piles exceed the desktop footprint");
        for(int id:layout.order){
            const auto& p=layout.trays[id];
            for(const auto& face:art::trayFaces(layout.positions[id]))for(const auto& corner:face){
                const float x=scene.offsetX+art::faceX+(corner.x-art::faceX)*.92f;
                const float y=scene.offsetY+240+(corner.y-218)*.92f;
                require(x>=0 && x<=scene.width && y>=0 && y<=scene.height,"An ingredient box extends outside the desktop canvas");
                if(isSeasoning(id))require(y<art::saucepanSpot.y-art::saucepanHeight/2,"A seasoning box is over the soup pot");
            }
            require(isSeasoning(id)?p.center.x<190:p.center.x>190,"Pantry ingredients crossed their assigned kitchen side");
        }
        for(bool left:{true,false}){
            std::vector<TrayPosition> positions;
            for(int slot=0;slot<(left?18:20);++slot){
                const auto p=art::traySlot(left,slot);
                require(art::trayFits(p,positions),"A default prefix contains a fully hidden or colliding box");
                if(!p.layer)require(!p.flipped,"Default ground-level trays use different orientations");
                positions.push_back(p);
            }
        }
        kitchen::Motion motion;motion.restorePot(game.portions);const auto pieces=motion.toppings.count;
        for(int frame=0;frame<30*60;++frame){motion.now=(frame+1)/60.;motion.pointer({},1.f/60);require(!motion.step(1.f/60),"An idle action produces a cooking toss");}
        require(motion.toppings.count==pieces && motion.visible==game.portions && motion.pan.length()==0,"Idle actions add ingredients or move the player's wok");
        std::printf("Delayed sleep, four idle gestures, input interruption, busy/empty pantry and compact %dx%d tray piles passed.\n",scene.width,scene.height);
    }
    Gdiplus::GdiplusShutdown(token);
}
