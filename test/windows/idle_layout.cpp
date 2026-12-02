#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/pet_view.h"
#include <cstdio>
#include <cstdlib>

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
float trayGap(const art::TrayPlacement& a,const art::TrayPlacement& b){
    std::array<kitchen::Vec,6> first{},second{};
    for(int i=0;i<6;++i){
        const auto corner=art::trayHull[i];
        first[i]=a.center+kitchen::Vec{corner.x*(a.mirrored?-1:1),corner.y}*a.scale;
        second[i]=b.center+kitchen::Vec{corner.x*(b.mirrored?-1:1),corner.y}*b.scale;
    }
    float gap=-10000;
    for(const auto& outline:{first,second})for(int i=0;i<6;++i){
        const auto edge=outline[(i+1)%6]-outline[i];
        const auto axis=kitchen::Vec{-edge.y,edge.x}*(1/edge.length());
        float minA=10000,maxA=-10000,minB=10000,maxB=-10000;
        for(auto point:first){const float p=point.dot(axis);minA=std::min(minA,p);maxA=std::max(maxA,p);}
        for(auto point:second){const float p=point.dot(axis);minB=std::min(minB,p);maxB=std::max(maxB,p);}
        gap=std::max(gap,std::max(minA-maxB,minB-maxA));
    }
    return gap;
}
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

        for(int id=0;id<ingredientCount;++id)game.equipped|=ingredientBit(id);
        const auto scene=art::sceneLayout(game);
        const art::PetViewport viewport{scene, float(scene.width)*.8f, float(scene.height)*1.2f};
        require(viewport.ingredientAt(game,-1,20)==-1 && viewport.ingredientAt(game,20,viewport.height)==-1,
                "A pointer outside the pet window selected a tray");
        const auto gaze=viewport.gaze((art::faceX+scene.offsetX)*.8f,art::eyeY*1.2f);
        require(gaze.length()<.001f,"Window scaling displaced the pet's eye line");
        const art::TrayLayout layout(game.equipped);
        require(scene.width<720 && scene.height>=420 && scene.height<480,"The new pantry is still stretched horizontally or excessively tall");
        float low=10000,high=-10000;int facing[2]={};
        for(int id=0;id<ingredientCount;++id){
            const auto& p=layout.trays[id];++facing[p.mirrored];
            low=std::min(low,p.center.y);high=std::max(high,p.center.y);
            for(const auto& corner:art::trayHull){
                const float x=scene.offsetX+art::faceX+(p.center.x+(p.mirrored?-corner.x:corner.x)*p.scale-art::faceX)*.92f;
                const float y=240+(p.center.y+corner.y*p.scale-218)*.92f;
                require(x>=0 && x<=scene.width && y>=0 && y<=scene.height,"An ingredient box extends outside the desktop canvas");
            }
            const float x=art::faceX+(p.center.x-art::faceX)*.92f;
            const float y=240+(p.center.y+4*p.scale-218)*.92f;
            require(art::hitTray(game,x,y)==id,"Mirrored box hit testing no longer matches its visible position");
            require(viewport.ingredientAt(game,(x+scene.offsetX)*.8f,y*1.2f)==id,
                    "Scaled tray hover disagrees with its visible position");
            require(isSeasoning(id)?p.center.x<190:p.center.x>190,"Pantry ingredients crossed their assigned kitchen side");
        }
        require(low<60 && high>350 && facing[0]>8 && facing[1]>8,"The pantry lacks upper, lower or crossed box placements");
        for(int count=1;count<=ingredientCount;++count){
            std::array<int,ingredientCount> columns{};int maximumColumn=0;
            for(int index=0;index<count;++index){
                const auto placement=art::traySlot(true,index,1.4f,count);
                const int column=int(std::lround((78-placement.center.x-(placement.mirrored?37.f:0.f))/74));
                require(column>=0 && column<ingredientCount,"A herringbone slot has an invalid column");
                ++columns[column];maximumColumn=std::max(maximumColumn,column);
                float nearestTurned=10000;
                for(int other=0;other<count;++other)if(other!=index){
                    const auto neighbour=art::traySlot(true,other,1.4f,count);
                    const float gap=trayGap(placement,neighbour);
                    require(gap>=.5f,"Packed boxes overlap instead of meeting end to side");
                    if(placement.mirrored!=neighbour.mirrored)nearestTurned=std::min(nearestTurned,gap);
                }
                if(count>1)require(nearestTurned<5,"A box has no close perpendicular neighbour in the herringbone packing");
            }
            for(int column=1;column<=maximumColumn;++column)
                require(columns[column]<columns[column-1],"The pixel-circle outline does not taper towards its outer edge");
        }
        kitchen::Motion motion;motion.restorePot(game.portions);const auto pieces=motion.toppings.count;
        for(int frame=0;frame<30*60;++frame){motion.now=(frame+1)/60.;motion.pointer({},1.f/60);require(!motion.step(1.f/60),"An idle action produces a cooking toss");}
        require(motion.toppings.count==pieces && motion.visible==game.portions && motion.pan.length()==0,"Idle actions add ingredients or move the player's wok");
        std::printf("Delayed sleep, four idle gestures, input interruption, busy/empty pantry and crossed %dx%d tray layout passed.\n",scene.width,scene.height);
    }
    Gdiplus::GdiplusShutdown(token);
}
