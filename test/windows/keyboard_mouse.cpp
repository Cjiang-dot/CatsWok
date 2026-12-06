#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

// Exercise the real keyboard/frame handlers without moving the user's cursor.
POINT sampledCursor{100,100};
BOOL sampleCursor(LPPOINT point){*point=sampledCursor;return TRUE;}
#define GetCursorPos sampleCursor
#include "platform/windows/main.cpp"
#undef GetCursorPos
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include "../fixture_content.h"

void require(bool passed,const char* message){
    if(!passed){std::fprintf(stderr,"%s\n",message);std::exit(1);}
}

void checkFlatDishAndPop(){
    for(int count:{0,12,96,kitchen::ToppingPile::capacity}){
        const art::DishHeap heap(count);float crown=0;
        for(int i=0;i<512;++i){
            const auto point=heap.point(i);
            require(std::abs(point.X)<heap.width+1 && point.Y>=6-std::hypot(heap.foot,heap.height)-1 &&
                    point.Y<=6+heap.foot+1,"Flat dish particles escape their illustrated heap");
            if(point.Y<6-heap.height*.75f)crown=std::max(crown,std::abs(point.X));
        }
        require(crown>heap.width*.3f,"Flat serving regains a narrow pointed crown");
    }
    bool squash=false,stretch=false;
    for(int frame=0;frame<60;++frame){
        const auto pop=art::servingPop(frame/60.f);
        require(pop.x>.7f && pop.x<1.4f && std::abs(pop.x*pop.y-1)<.001f,"Serving bounce collapses or changes area");
        squash|=pop.x>1.08f && pop.y<.94f;
        stretch|=pop.x<.98f && pop.y>1.02f;
        if(frame>=40)require(pop.x==1 && pop.y==1,"Serving bounce does not return to its original shape");
    }
    require(squash && stretch,"Serving has no visible squash and rebound");
}

void checkHeavyRiceVisible(){
    Game game({},false);
    game.portions={};game.inventory.shownIds.clear();game.inventory.bind();
    for(int kind:{fixture::food("egg"),fixture::food("sausage"),fixture::food("scallion")}){
        game.portions={};game.portions[kind]=336;
        // Keep the same topping arrangement when comparing visible staple pixels.
        kitchen::Motion motion(42);motion.restorePot(game.portions);
        require(motion.isHeavy(),"Rice visibility fixture does not enter heavy mode");
        for(kitchen::Vec tilt:{kitchen::Vec{0,0},kitchen::Vec{0,16},kitchen::Vec{0,-16},kitchen::Vec{11,11},kitchen::Vec{-11,-11}}){
            motion.panTarget=tilt;
            for(int frame=0;frame<75;++frame){
                motion.now+=1./60;
                for(int sub=0;sub<4;++sub)motion.step(1.f/240);
            }
            Gdiplus::Bitmap visible(384,422,PixelFormat32bppARGB),covered(384,422,PixelFormat32bppARGB);
            {Gdiplus::Graphics g(&visible);g.Clear(Gdiplus::Color(255,255,255,255));art::draw(g,game,motion);}
            for(auto& grain:motion.grains)grain.opacity=0;
            {Gdiplus::Graphics g(&covered);g.Clear(Gdiplus::Color(255,255,255,255));art::draw(g,game,motion);}
            int pixels=0;
            for(int y=170;y<295;++y)for(int x=85;x<295;++x){
                Gdiplus::Color a,b;visible.GetPixel(x,y,&a);covered.GetPixel(x,y,&b);
                if(a.GetValue()!=b.GetValue())++pixels;
            }
            std::printf("Heavy staple kind %d, tilt %.0f/%.0f: %d pixels.\n",kind,tilt.x,tilt.y,pixels);
            require(pixels>=80,"The heavy topping tower completely conceals the staple");
            for(auto& grain:motion.grains)grain.opacity=1;
            }
    }
}

int main(int argc,char** argv){
    if(argc!=2)return 2;
    const auto file=std::filesystem::path(argv[1])/L"input.txt";
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    checkFlatDishAndPop();
    checkHeavyRiceVisible();
    {
        App app(GetModuleHandleW(nullptr),file);
        app.session.game.paused=false;
        app.session.game.portions={};app.session.game.progress=app.session.game.tosses=0;
        app.session.game.heavyWorked=app.session.game.heavyTarget=0;
        app.session.game.inventory.shownIds={"core:ingredient/scallion"};app.session.game.inventory.bind();
        app.session.motion.restorePot({});
        app.session.startClock(1);app.havePointer=true;app.pointer=sampledCursor;
        for(int i=0;i<8;++i){
            const POINT previous=app.pointer;
            sampledCursor.x+=12;
            app.onKey();
            require(app.pointer.x==previous.x && app.pointer.y==previous.y,
                    "Adding food discards pending mouse movement");
            app.tick(1+(i+1)/60.);
            require(std::abs(app.session.motion.pan.x-std::min(16.f,(i+1)*12*.18f))<.001f,
                    "Typing interrupts normal mouse follow");
            require(app.pointer.x==sampledCursor.x,"Frame does not consume the mouse sample");
        }
        require(app.session.game.progress==8 && app.session.game.portions[fixture::food("scallion")]==8,"Input test lost keystrokes");
        app.havePointer=false;
        app.onKey();
        require(app.havePointer && app.pointer.x==sampledCursor.x,"First keyboard input cannot initialise mouse sampling");
        double time=app.session.motion.now;
        auto move=[&](LONG x,LONG y,float dt){
            sampledCursor.x+=x;sampledCursor.y+=y;time+=dt;app.tick(time);
        };
        for(int i=0;i<10;++i)move(10,0,.04f);
        move(-36,0,.025f);
        require(app.session.motion.grains[0].phase==kitchen::GrainPhase::climbing,"Frame handler does not trigger the toss");
        for(int i=0;i<20 && app.session.motion.grains[0].phase!=kitchen::GrainPhase::airborne;++i)
            move(0,0,1.f/60);
        require(app.session.motion.grains[0].phase==kitchen::GrainPhase::airborne,"Frame follow fixture did not take off");
        const auto before=app.session.motion.pan;
        move(-5,2,1.f/60);
        require((app.session.motion.pan-before-kitchen::Vec{-5,2}*.18f).length()<.001f,
                "Frame handler defers mouse following until the catch");
        const auto held=app.session.motion.wokPose();
        for(int i=0;i<45;++i){
            move(0,0,1.f/60);
            const auto pose=app.session.motion.wokPose();
            require((pose.center-held.center).length()<.001f && std::abs(pose.angle-held.angle)<.001f,
                    "Toss animation moves the pot after the player stops");
        }
        app.session.game.heavyQualified=true;app.session.game.heavyWorked=450;app.session.game.heavyTarget=1800;
        app.session.game.dirty=true;require(app.session.game.save(),"Qualified heavy progress cannot be saved");
        Game loaded(file);
        require(loaded.heavyQualified && loaded.heavyWorked==450 && loaded.heavyTarget==1800,
                "Heavy height qualification or progress is lost on reload");
        kitchen::Motion resumed;
        resumed.restorePot(loaded.portions,loaded.tosses,loaded.heavyWorked,loaded.heavyTarget,loaded.heavyQualified);
        require(resumed.isHeavy() && std::abs(resumed.heavyWorked-.45f)<.001f,
                "Qualified heavy progress cannot resume");
        kitchen::Motion legacy;
        legacy.restorePot(loaded.portions,loaded.tosses,450,1800);
        require(!legacy.isHeavy(),"Old count-based heavy progress bypasses the eye-height condition");
        loaded.advance(Game::Action::heavyToss);
        require(!loaded.heavyQualified && loaded.heavyTarget==0,"Serving retains old heavy height qualification");
        loaded.heavyWorked=2500;loaded.heavyTarget=5000;loaded.heavyQualified=true;
        require(loaded.save(),"Save five-second charge");
        Game reopened(file);
        require(reopened.heavyWorked==2500 && reopened.heavyTarget==5000,
                "Five-second charge changed on reload");
        int previous=0;
        for(int amount:{0,1,47,48,95,96,144,192,240,1000,INT_MAX}){
            Game ordinary(file.wstring()+L".ordinary");ordinary.portions[fixture::food("egg")]=amount;
            const int needed=ordinary.requiredTosses();
            require(needed>=3 && needed<=8 && needed>=previous,"Ordinary toss requirements exceed their range");
            previous=needed;
            for(int toss=1;toss<=needed;++toss)
                require(ordinary.advance(Game::Action::toss)==(toss==needed),
                        "Mouse-only serving takes more than the advertised toss count");
            require(ordinary.coins==ordinary.lastReward.total() && ordinary.lastReward.heavy==0,"Ordinary serving reward is incorrect");
        }
        Game maximum(file.wstring()+L".maximum");std::fill(maximum.portions.begin(),maximum.portions.end(),INT_MAX);
        require(maximum.requiredTosses()==8,"Large legacy portions exceed eight tosses");
        app.session.game=Game(file.wstring()+L".heavy");app.session.game.paused=false;
        app.session.game.portions[fixture::food("egg")]=336;app.session.game.portions[fixture::food("soy")]=1;app.session.game.blend=45;app.session.game.progress=100;
        fixture::grant(app.session.game,"core:wok/aged"); // This regression fixture exercises the highest unlocked tier.
        app.session.motion.restorePot(app.session.game.portions,0,4990,5000,true);
        ++app.session.game.portions[fixture::food("sausage")];app.session.motion.season(app.session.motion.now,fixture::food("sausage"));
        move(12,0,1.f/60);
        require(app.session.game.coins==0 && app.session.motion.awaitingHeavyToss(),"Heavy countdown serves instead of waiting for the player");
        for(int i=0;i<60;++i)move(0,0,1.f/60);
        require(app.session.game.coins==0,"Ready heavy meal serves while the player is idle");
        for(int i=0;i<10;++i)move(10,0,.04f);
        move(-36,0,.025f);
        require(app.session.motion.finishingHeavyToss() && app.session.game.coins==0,"Ready heavy meal does not start its one manual toss");
        for(int i=0;i<100 && app.session.game.coins==0;++i)move(0,0,1.f/60);
        const auto heavyPayment=app.session.game.lastReward.total();
        require(app.session.game.coins==heavyPayment && app.session.game.lastReward.heavy==25 && app.session.game.lastPortions[fixture::food("egg")]==336 && app.session.game.lastPortions[fixture::food("sausage")]==1,
                "One manual finishing toss does not serve exactly one meal");
        require(app.session.motion.boxedToppings.count==337,
                "Immediate boxing loses the pending last sprinkle");
        for(const auto& g:app.session.motion.grains)
            require(g.phase==kitchen::GrainPhase::resting || g.phase==kitchen::GrainPhase::settling,
                    "Heavy completion adds an automatic toss");
        for(int i=0;i<120;++i)move(0,0,1.f/60);
        require(app.session.game.coins==heavyPayment,"Heavy completion pays a duplicate reward");
        std::error_code error;
        std::filesystem::remove(file,error);
    }
    Gdiplus::GdiplusShutdown(token);
    std::puts("Keyboard and toss frames preserve live mouse following.");
}
