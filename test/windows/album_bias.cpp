#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
HWND testForeground=nullptr,testOver=nullptr;
POINT testCursor{2000,1000};
HWND fakeForeground(){return testForeground;}
HWND fakeWindowAt(POINT){return testOver;}
BOOL fakeCursor(LPPOINT p){*p=testCursor;return TRUE;}
#define GetForegroundWindow fakeForeground
#define WindowFromPoint fakeWindowAt
#define GetCursorPos fakeCursor
#include "platform/windows/main.cpp"
#undef GetForegroundWindow
#undef WindowFromPoint
#undef GetCursorPos
#include <cstdio>
#include <cstdlib>
#include "../fixture_content.h"
void require(bool pass,const char* reason){if(!pass){std::fprintf(stderr,"%s\n",reason);std::exit(1);}}
RAWINPUT enter(bool up=false){RAWINPUT raw{};raw.header.hDevice=reinterpret_cast<HANDLE>(1);raw.data.keyboard.VKey=VK_RETURN;raw.data.keyboard.MakeCode=28;raw.data.keyboard.Flags=up?RI_KEY_BREAK:0;return raw;}
int main(){
    Gdiplus::GdiplusStartupInput start;ULONG_PTR token=0;require(Gdiplus::GdiplusStartup(&token,&start,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-album-bias-"+std::to_wstring(GetCurrentProcessId()));std::filesystem::create_directories(root);
        const auto instance=GetModuleHandleW(nullptr);WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=shopProc;type.lpszClassName=shopClass;require(RegisterClassW(&type)!=0,"Shop registration failed");
        {
            App app(instance,root/L"input.txt");const auto shop=CreateWindowExW(0,shopClass,L"Regression settings",WS_POPUP,0,0,820,650,nullptr,nullptr,instance,&app);require(shop!=nullptr,"Settings window failed");
            app.session.game.kitchenTab=5;app.session.game.controls.toss=TossControl::keyboard;app.session.game.controls.key={VK_RETURN,28,0};app.session.syncEquipment();testForeground=shop;
            require(app.kitchenHasInput() && !(!app.controls.acceptsToss(app.keyFocus())),"Settings foreground still blocks the configured toss key");
            SendMessageW(shop,WM_KEYDOWN,VK_RETURN,1|(28<<16));app.onKeyboard(enter());
            require(app.session.motion.tossSerial==1 && app.session.game.progress==0 && app.session.game.portions==PortionBag{},"Enter cannot toss in settings, or also adds ingredients");app.onKeyboard(enter(true));
            app.session.game.kitchenTab=0;require((!app.controls.acceptsToss(app.keyFocus())),"Shop purchase page allows accidental toss keys");app.session.game.kitchenTab=5;
            const auto modal=CreateWindowExW(0,L"STATIC",L"Modal test",WS_POPUP,0,0,100,100,shop,nullptr,instance,nullptr);testForeground=modal;
            require((!app.controls.acceptsToss(app.keyFocus())),"GM/owned-modal input incorrectly starts a toss");DestroyWindow(modal);testForeground=shop;
            app.controls.kitchen.capturingKey=true;require((!app.controls.acceptsToss(app.keyFocus())) && app.mouseMotionBlocked(testCursor),"Binding capture is not isolated");app.controls.kitchen.capturingKey=false;
            testOver=shop;require(app.mouseMotionBlocked(testCursor),"Pointer over settings is not blocked");testOver=nullptr;
            require(!app.mouseMotionBlocked(testCursor),"Moving outside the foreground kitchen still disables the wok");
            app.session.game.controls.toss=TossControl::mouse;app.session.game.controls.gesture=MouseGesture::uniform;app.session.motion=art::Motion{};app.session.syncEquipment();app.session.startClock(1);app.havePointer=true;app.pointer=testCursor;
            double now=1;for(int n=0;n<10;++n){testCursor.x+=10;now+=.04;app.tick(now);}for(int n=0;n<3;++n){testCursor.x-=10;now+=.04;app.tick(now);}
            require(app.session.motion.tossSerial==1,"Mouse cannot toss outside the still-open settings page");
            app.session.game.controls.toss=TossControl::keyboard;app.session.motion=art::Motion{};app.session.syncEquipment();PortionBag heap{};heap[fixture::food("egg")]=300;app.session.game.portions=heap;app.session.motion.restorePot(heap,0,0,1700,true);app.onKeyboard(enter());
            for(int n=0;n<150;++n){now+=.016;app.tick(now);}
            require(app.session.motion.awaitingHeavyToss() && app.session.game.coins==0,"Heavy keyboard charge is blocked by foreground settings");
            app.onKeyboard(enter(true));app.onKeyboard(enter());require(app.session.motion.finishingHeavyToss(),"Charged heavy pot cannot launch from settings");app.onKeyboard(enter(true));
            app.menuOpen=true;require((!app.controls.acceptsToss(app.keyFocus())) && app.mouseMotionBlocked(testCursor),"Context menu input is not isolated");app.menuOpen=false;
            DestroyWindow(shop);testForeground=testOver=nullptr;
        }
        UnregisterClassW(shopClass,instance);
        Game food(root/L"food.txt");fixture::showAll(food);
        food.prefer(fixture::food("egg"));
        for(int chance:biasRates){food.setBiasChance(chance);food.random.seed(410+chance);int hits=0;
            for(int n=0;n<20000;++n){food.batchKind=fixture::food("egg");const int chosen=food.drawIngredient();hits+=chosen==fixture::food("egg");require(chosen>=0 && food.displayed(chosen),"Sampler invented a hidden ingredient");}
            require(std::abs(hits/20000.0-chance/100.0)<.018,"Full-pantry preference does not match the selected absolute probability");
            std::printf("Full 33 trays, %d%% target: %.2f%% observed.\n",chance,hits/200.0);
        }
        const int skeweredEggs=taste::dishAt(3,2);
        food.preferDish(skeweredEggs);food.setBiasChance(80);const auto group=food.biasPool();int selected=0;
        for(int n=0;n<20000;++n)selected+=group[food.drawIngredient()];require(std::abs(selected/20000.0-.8)<.018,"Recipe-group probability is not 80 percent");
        require(food.preferredSlot==skeweredEggs && food.favorite==-1 && food.biasedIngredient(fixture::food("egg")) && food.biasedIngredient(fixture::food("chilli")) && !food.biasedIngredient(fixture::food("beef")),"Dish preference marks the wrong ingredient set");
        PortionBag p{};p[fixture::food("chilli")]=10;p[fixture::food("egg")]=1;p[fixture::food("ham")]=5;std::array<int,taste::count> records{};
        require(taste::choose(p,Staples(fixture::base("rice")),false,1,records,2)==2,"An explicitly preferred dish is ignored while it still matches");
        p[fixture::food("egg")]=0;require(taste::choose(p,Staples(fixture::base("rice")),false,1,records,2)!=2,"Recipe preference bypasses actual ingredient conditions");
        p={};p[fixture::food("egg")]=5;require(taste::choose(p,Staples(fixture::base("rice")),false,1,records,taste::dishAt(3,0))!=taste::dishAt(3,0),"Recipe preference bypasses stall eligibility");
        food.inventory.shownIds={"core:ingredient/scallion"};food.inventory.bind();for(int n=0;n<100;++n)require(food.drawIngredient()==fixture::food("scallion"),"Missing preferred group prevents fallback to available food");
        fixture::showAll(food);food.setBiasChance(20);food.prefer(fixture::food("egg"));for(int expected:{40,80,90}){food.prefer(fixture::food("egg"));require(food.biasChance==expected,"Box clicks do not advance green/blue/yellow/red strengths");}food.prefer(fixture::food("egg"));require(food.favorite==-1,"Red strength does not cycle to off");
        food.preferDish(2);food.setBiasChance(40);food.dirty=true;require(food.save(),"Preference save failed");Game loaded(food.file);
        require(loaded.preferredSlot==2 && loaded.biasChance==40 && loaded.favorite==-1,"Dish target and strength do not persist");
        p={};p[fixture::food("scallion")]=1000;p[fixture::food("egg")]=1;const auto image=taste::iconAmounts(skeweredEggs,p);require(image[fixture::food("egg")]>image[fixture::food("scallion")] && p[fixture::food("egg")]==1,"Album does not emphasize its main ingredient or changes the saved snapshot");
        Game display(root/L"display.txt");display.kitchenTab=4;backkitchen::UI ui;Gdiplus::Bitmap canvas(820,650,PixelFormat32bppARGB);
        {Gdiplus::Graphics g(&canvas);ui.paint(g,display,820,650);}auto box=ui.stallSlotBox(0,820);Gdiplus::Color color;canvas.GetPixel(int(box.X+12),int(box.Y+12),&color);
        require(color.GetRed()<235 && std::abs(int(color.GetRed())-int(color.GetGreen()))<12,"The whole locked card is not grey");
        auto button=ui.stallSlotPreference(2,820);require(ui.click(display,button.X+10,button.Y+10,820,650) && display.preferredSlot==2,"Dish preference button is not clickable");
        display.kitchenTab=5;ui.settingsPage=1;const auto gesture=display.controls.gesture;ui.click(display,80,520,820,650);require(display.controls.gesture==gesture,"Bias settings accidentally switch the hidden mouse gesture option");
        require(ui.click(display,260,300,820,650) && display.biasChance==40,"Settings color strength choice is not applied");
        for(const auto& entry:std::filesystem::directory_iterator(root))std::filesystem::remove(entry.path());std::filesystem::remove(root);
        std::puts("Foreground-settings toss, mouse-outside control, real probability buckets, dish selection, grey locks and preference persistence passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
