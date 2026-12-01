#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
HWND testForeground=nullptr;
HWND hiddenForeground(){return testForeground;}
#define GetForegroundWindow hiddenForeground
#include "platform/windows/main.cpp"
#undef GetForegroundWindow
#include <cstdio>
#include <fstream>
#include <cstdlib>
#include <memory>
void require(bool pass,const char* reason){if(!pass){std::fprintf(stderr,"%s\n",reason);std::exit(1);}}
RAWINPUT key(unsigned vk,unsigned scan,bool up=false,unsigned flags=0){RAWINPUT raw{};raw.header.hDevice=reinterpret_cast<HANDLE>(1);raw.header.dwType=RIM_TYPEKEYBOARD;raw.data.keyboard.VKey=USHORT(vk);raw.data.keyboard.MakeCode=USHORT(scan);raw.data.keyboard.Flags=USHORT(flags|(up?RI_KEY_BREAK:0));return raw;}
LPARAM keyMessage(unsigned scan,bool repeat=false,bool extended=false){return 1|(LPARAM(scan)<<16)|(repeat?(LPARAM(1)<<30):0)|(extended?(LPARAM(1)<<24):0);}
void settle(App& app) {
    const int before = app.session.game.tosses;
    double now = app.session.motion.now;
    app.session.startClock(now);
    for (int n = 0; n < 300; ++n) {
        now += 1. / 240;
        if (app.session.step(now, {}) || app.session.game.tosses != before) return;
    }
    require(false, "Food flight never completes");
}
bool gestureAt(bool strict,float pullSpeed,int hz,kitchen::Vec axis={1,0}){
    auto storage=std::make_unique<kitchen::Motion>();auto& motion=*storage;motion.controls(true,strict);
    auto leg=[&](float distance,float duration){float elapsed=0;while(elapsed<duration){const float dt=std::min(1.f/hz,duration-elapsed);motion.now+=dt;motion.pointer(axis*(distance/duration*dt),dt);elapsed+=dt;}};
    leg(100,.4f);leg(-60,60/pullSpeed);
    return motion.tossSerial!=0;
}
int main(){
    Gdiplus::GdiplusStartupInput input;ULONG_PTR graphics=0;require(Gdiplus::GdiplusStartup(&graphics,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-input-settings-"+std::to_wstring(GetCurrentProcessId()));std::filesystem::create_directories(root);
        const auto instance=GetModuleHandleW(nullptr);WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=shopProc;type.lpszClassName=shopClass;
        require(RegisterClassW(&type)!=0,"Settings test window registration failed");
        {
            App app(instance,root/L"save.txt");
            require(app.session.game.controls.toss==TossControl::mouse && app.session.game.controls.mouseAdd==0 && app.session.game.controls.gesture==MouseGesture::slowFast,"Old save defaults change the original controls");
            const auto shop=CreateWindowExW(0,shopClass,L"Settings test",WS_POPUP,0,0,820,650,nullptr,nullptr,instance,&app);require(shop!=nullptr,"Hidden settings window failed");
            testForeground=shop;app.controls.kitchen.setTab(app.session.game,5);
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(300,230));require(app.session.game.controls.toss==TossControl::keyboard,"Keyboard mode button does not switch control");
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(400,275));require(app.controls.kitchen.capturingKey,"Rebind button does not wait for keyboard input");
            const auto before=app.session.game.portions;const int progress=app.session.game.progress;
            app.onKeyboard(key('K',0x25));SendMessageW(shop,WM_KEYDOWN,'K',keyMessage(0x25));
            require(!app.controls.kitchen.capturingKey && app.session.game.controls.key.vk=='K' && app.session.game.controls.key.scan==0x25,"First key press does not record physical K");
            require(app.session.game.portions==before && app.session.game.progress==progress && app.session.motion.tossSerial==0,"Rebinding accidentally cooks or tosses");
            app.onKeyboard(key('K',0x25));SendMessageW(shop,WM_KEYDOWN,'K',keyMessage(0x25,true));
            app.onKeyboard(key('K',0x25,true));SendMessageW(shop,WM_KEYUP,'K',keyMessage(0x25));
            require(!app.controls.captured,"Captured key never releases its suppression");
            Game saved(app.session.game.file);require(saved.controls.key.scan==0x25 && saved.controls.toss==TossControl::keyboard,"Binding does not persist immediately");

            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(400,275));SendMessageW(shop,WM_KEYDOWN,VK_ESCAPE,keyMessage(1));
            require(IsWindow(shop) && app.session.game.controls.key.vk=='K' && !app.controls.kitchen.capturingKey,"Escape changes binding or closes kitchen instead of cancelling");
            SendMessageW(shop,WM_KEYUP,VK_ESCAPE,keyMessage(1));
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(400,275));SendMessageW(shop,WM_KILLFOCUS,0,0);
            require(!app.controls.kitchen.capturingKey && app.session.game.controls.key.vk=='K',"Losing focus leaves capture armed");
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(400,275));SendMessageW(shop,WM_KEYDOWN,VK_RIGHT,keyMessage(0x4D,false,true));
            require(app.session.game.kitchenTab==5 && app.session.game.controls.key.matches(VK_RIGHT,0x4D,RI_KEY_E0) && !app.session.game.controls.key.matches(VK_NUMPAD6,0x4D,0),"Arrow binding navigates tabs or confuses numpad keys");
            app.onKeyboard(key(VK_RIGHT,0x4D));require(app.session.motion.tossSerial==0,"Raw event following capture bypasses suppression");app.onKeyboard(key(VK_RIGHT,0x4D,true));
            SendMessageW(shop,WM_KEYUP,VK_RIGHT,keyMessage(0x4D,false,true));app.pressed.clear();

            // Both fixed gesture choices must switch and persist at high DPI.
            for(float scale:{1.f,2.5f}){
                app.kitchenScale=scale;SetWindowPos(shop,nullptr,0,0,int(820*scale),int(650*scale),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
                const auto mousePage=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,scale);
                SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(570*scale),int(230*scale)));
                require(app.session.game.controls.toss==TossControl::both && app.session.motion.mouseTossEnabled && app.session.motion.keyTossEnabled,"Combined mode button does not enable both inputs at high DPI");
                require(mousePage!=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,scale),"Combined mode does not invalidate settings cache");
                Game bothSaved(app.session.game.file);require(bothSaved.controls.toss==TossControl::both && bothSaved.controls.key.vk==VK_RIGHT,"Combined mode or previous key binding is not saved");
                SendMessageW(shop,WM_KEYDOWN,VK_RIGHT,keyMessage(0x4D,false,true));
                require(app.session.game.kitchenTab==5,"Combined mode's bound arrow key navigates the settings tabs");
                SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(300*scale),int(230*scale)));
                const auto strictPage=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,scale);
                SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(200*scale),int(520*scale)));
                Game easySaved(app.session.game.file);
                require(app.session.game.controls.gesture==MouseGesture::uniform && !app.session.motion.slowFastGesture && easySaved.controls.gesture==MouseGesture::uniform,"Uniform option does not apply and save at high DPI");
                require(strictPage!=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,scale),"Gesture choice leaves cached settings stale");
                SendMessageW(shop,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(int(200*scale),int(520*scale)));
                SendMessageW(shop,WM_MOUSEMOVE,MK_LBUTTON,MAKELPARAM(int(900*scale),int(520*scale)));
                SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(900*scale),int(520*scale)));
                require(app.session.game.controls.gesture==MouseGesture::uniform,"Removed slider still changes the gesture while dragging");
                SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(600*scale),int(520*scale)));
                Game strictSaved(app.session.game.file);
                require(app.session.game.controls.gesture==MouseGesture::slowFast && app.session.motion.slowFastGesture && strictSaved.controls.gesture==MouseGesture::slowFast,"Slow-fast option does not apply and save at high DPI");
            }
            app.kitchenScale=1;SetWindowPos(shop,nullptr,0,0,820,650,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(60,385));SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(310,385));SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(560,385));
            require(app.session.game.controls.mouseAdd==7,"Three mouse-button toggles are not independent");
            app.session.game.controls.gesture=MouseGesture::uniform;app.session.game.dirty=true;require(app.session.game.save(),"Settings save failed");Game reloaded(app.session.game.file);
            require(reloaded.controls.mouseAdd==7 && reloaded.controls.gesture==MouseGesture::uniform && reloaded.kitchenTab==5,"Settings or selected tab do not survive restart");

            testForeground=nullptr;app.session.game.controls.key={'K',0x25,0};app.controls.captured.reset();app.session.syncEquipment();app.session.motion.restorePot({});
            const unsigned serial=app.session.motion.tossSerial;app.onKeyboard(key('K',0x25));
            require(app.session.motion.tossSerial==serial+1 && app.session.game.progress==progress && app.session.game.portions==before,"Bound key does not immediately toss without adding ingredients");
            for(int n=0;n<20;++n)app.onKeyboard(key('K',0x25));settle(app);
            app.session.motion.keyCharge(true,1);require(app.session.motion.tossSerial==serial+1,"Key autorepeat or holding starts automatic tosses");app.onKeyboard(key('K',0x25,true));
            app.onKeyboard(key('A',0x1E));require(app.session.game.portions[scallion]==1,"Other keyboard keys stop adding ingredients");app.onKeyboard(key('A',0x1E,true));
            const auto count=taste::total(app.session.game.portions);app.session.game.controls.mouseAdd=1;
            app.mouseButtons(2,RI_MOUSE_RIGHT_BUTTON_DOWN,false);app.mouseButtons(2,RI_MOUSE_RIGHT_BUTTON_UP,false);
            require(taste::total(app.session.game.portions)==count,"Disabled mouse button adds ingredients");
            app.mouseButtons(2,RI_MOUSE_LEFT_BUTTON_DOWN,false);app.mouseButtons(2,RI_MOUSE_LEFT_BUTTON_DOWN,false);
            require(taste::total(app.session.game.portions)==count+1,"Holding a mouse button repeatedly adds ingredients");
            app.mouseButtons(2,RI_MOUSE_LEFT_BUTTON_UP,false);app.mouseButtons(2,RI_MOUSE_LEFT_BUTTON_DOWN,true);app.mouseButtons(2,RI_MOUSE_LEFT_BUTTON_UP,true);
            require(taste::total(app.session.game.portions)==count+1,"Clicks on own UI add ingredients");
            app.session.game.controls.mouseAdd=6;app.mouseButtons(3,RI_MOUSE_RIGHT_BUTTON_DOWN|RI_MOUSE_MIDDLE_BUTTON_DOWN,false);
            require(taste::total(app.session.game.portions)==count+3,"Right and middle button presses do not add one each");
            testForeground=shop;RAWINPUT mouse{};mouse.header.dwType=RIM_TYPEMOUSE;mouse.data.mouse.usButtonFlags=RI_MOUSE_RIGHT_BUTTON_DOWN;app.onMouse(mouse);
            require(taste::total(app.session.game.portions)==count+3,"Raw clicks in kitchen are not excluded");testForeground=nullptr;

            app.session.game.controls.toss=TossControl::both;app.session.game.controls.gesture=MouseGesture::uniform;app.session.motion.restorePot({});app.session.syncEquipment();
            const auto foodBefore=app.session.game.portions;const auto launches=app.session.motion.tossSerial;const int tossesBefore=app.session.game.tosses;
            for(int n=0;n<10;++n){app.session.motion.now+=.04;app.session.motion.updateInput({10,0},.04f,false);}
            for(int n=0;n<3;++n){app.session.motion.now+=.04;app.session.motion.updateInput({-10,0},.04f,false);}
            require(app.session.motion.tossSerial==launches+1,"Combined mode ignores the mouse gesture");
            app.onKeyboard(key('K',0x25));app.onKeyboard(key('K',0x25));
            require(app.session.motion.tossSerial==launches+1 && app.session.game.portions==foodBefore,"Pressing the toss key during a mouse flight relaunches food or adds an ingredient");
            settle(app);require(app.session.game.tosses==tossesBefore+1,"Combined mouse/key flight settles more than once");
            app.onKeyboard(key('K',0x25));require(app.session.motion.tossSerial==launches+1,"Holding the key queues another toss after landing");
            app.onKeyboard(key('K',0x25,true));app.onKeyboard(key('K',0x25));
            require(app.session.motion.tossSerial==launches+2,"Combined mode ignores a fresh keyboard toss");
            for(int n=0;n<6;++n){app.session.motion.now+=.02;app.session.motion.updateInput({n%2?40.f:-40.f,0},.02f,true);}
            require(app.session.motion.tossSerial==launches+2,"Mouse movement during a keyboard flight starts a second toss");
            settle(app);app.onKeyboard(key('K',0x25,true));

            Portions heavy{};heavy[egg]=300;app.session.game.portions=heavy;app.session.game.progress=100;app.session.game.coins=0;app.session.motion.restorePot(heavy,0,0,1700,true);
            app.onKeyboard(key('K',0x25));
            for(int n=0;n<180;++n){app.session.motion.now+=.016;app.session.motion.keyCharge(!app.controls.held.empty(),.016f);app.session.motion.step(.016f);}
            require(app.session.motion.awaitingHeavyToss() && app.session.game.coins==0,"Holding the bound key does not charge heavy pot or automatically serves");
            app.onKeyboard(key('K',0x25,true));app.onKeyboard(key('K',0x25));
            require(app.session.motion.finishingHeavyToss(),"Release and press does not launch the charged heavy pot");settle(app);
            require(app.session.game.coins==app.session.game.lastReward.total() && app.session.game.coins>0,"Keyboard-heavy finishing toss does not settle normally");app.onKeyboard(key('K',0x25,true));
            testForeground=shop;app.controls.kitchen.setTab(app.session.game,5);SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(730,625));
            require(app.session.game.controls.toss==TossControl::mouse && app.session.game.controls.gesture==MouseGesture::slowFast && app.session.game.controls.mouseAdd==0 && app.session.game.controls.key.vk==VK_SPACE,"Restore defaults changes the wrong settings");
            const auto pageKey=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,1);app.controls.kitchen.capturingKey=true;
            require(pageKey!=backkitchen::PageCache::fingerprint(app.controls.kitchen,app.session.game,820,650,1),"Capture status leaves cached settings stale");
            DestroyWindow(shop);testForeground=nullptr;
        }
        UnregisterClassW(shopClass,instance);
        // Constant-speed returns must work at the relaxed endpoint, but not the original endpoint.
        for(bool strict:{false,true}){kitchen::Motion motion;motion.controls(true,strict);
            for(int n=0;n<10;++n){motion.now+=.04;motion.pointer({10,0},.04f);}
            for(int n=0;n<4;++n){motion.now+=.04;motion.pointer({-10,0},.04f);}
            require((motion.tossSerial>0)==(strict==0),"Sensitivity endpoint does not distinguish uniform stirring from strict tosses");
        }
        kitchen::Motion keyboard;keyboard.controls(false,0);
        for(int hz:{30,60,120,240})for(kitchen::Vec axis:{kitchen::Vec{1,0},kitchen::Vec{-1,0},kitchen::Vec{0,1},kitchen::Vec{0,-1},kitchen::Vec{.6f,.8f}}){
            require(gestureAt(false,250,hz,axis) && !gestureAt(true,250,hz,axis),"Two options do not preserve the original equal-speed behavior");
            require(gestureAt(false,1440,hz,axis) && gestureAt(true,1440,hz,axis),"Slow-send fast-return gesture fails in either mode");
            for(bool strict:{false,true}){
                auto still=std::make_unique<kitchen::Motion>();still->controls(true,strict);
                for(int n=0;n<30;++n){still->now+=1./hz;still->pointer(axis*4,1.f/hz);}
                require(still->tossSerial==0,"One-direction movement triggers a toss");
                auto jitter=std::make_unique<kitchen::Motion>();jitter->controls(true,strict);
                for(int n=0;n<30;++n){jitter->now+=1./hz;jitter->pointer(axis*(n%2?1.f:-1.f),1.f/hz);}
                require(jitter->tossSerial==0,"Tiny mouse jitter triggers a toss");
            }
        }
        for(int n=0;n<10;++n)keyboard.pointer({10,0},.04f);keyboard.pointer({-36,0},.025f);
        require(keyboard.tossSerial==0 && std::abs(keyboard.pan.x-9.52f)<.001f,"Keyboard mode permits mouse tosses or changes pan following");
        require(keyboard.keyToss() && keyboard.tossSerial==1,"Keyboard toss API is not immediate");
        kitchen::Motion mouseOnly;mouseOnly.controls(true,0);
        require(!mouseOnly.keyToss(),"Mouse-only mode accepts keyboard tosses");
        // Both inputs must share heavy-pot work instead of charging twice per frame.
        Portions heap{};heap[egg]=300;
        kitchen::Motion mouseHeavy,keyHeavy,bothHeavy;
        mouseHeavy.controls(true,false,1);keyHeavy.controls(false,true,1);bothHeavy.controls(true,true,1);
        for(auto* motion:{&mouseHeavy,&keyHeavy,&bothHeavy})motion->restorePot(heap,0,0,1700,true);
        for(int n=0;n<80;++n){const kitchen::Vec movement{n%2?12.f:-12.f,0};
            for(auto* motion:{&mouseHeavy,&keyHeavy,&bothHeavy})motion->now+=.016;
            mouseHeavy.updateInput(movement,.016f,false);keyHeavy.updateInput({},.016f,true);bothHeavy.updateInput(movement,.016f,true);
        }
        require(std::abs(mouseHeavy.heavyWorked-keyHeavy.heavyWorked)<.001f && std::abs(bothHeavy.heavyWorked-keyHeavy.heavyWorked)<.001f,"Combined heavy charge stacks mouse and keyboard time");
        require(!bothHeavy.keyToss(),"Combined heavy pot tosses before charge finishes");
        for(int n=0;n<40;++n){bothHeavy.now+=.016;bothHeavy.updateInput({},.016f,true);}
        require(bothHeavy.awaitingHeavyToss() && bothHeavy.tossSerial==0 && bothHeavy.keyToss(),"Combined heavy charge cannot finish with the keyboard");
        kitchen::Motion mouseFinish;mouseFinish.controls(true,true,0);mouseFinish.restorePot(heap,0,0,1700,true);
        for(int n=0;n<120;++n){mouseFinish.now+=.016;mouseFinish.updateInput({},.016f,true);}
        for(int n=0;n<10;++n){mouseFinish.now+=.04;mouseFinish.updateInput({10,0},.04f,false);}
        for(int n=0;n<3;++n){mouseFinish.now+=.04;mouseFinish.updateInput({-10,0},.04f,false);}
        require(mouseFinish.finishingHeavyToss() && mouseFinish.tossSerial==1,"Keyboard-charged combined heavy pot cannot finish with the mouse");
        for(int value:{-1,0,347,499,500,800,1000,1001}){
            const auto legacy=root/L"old-slider.txt";{std::ofstream out(legacy);out<<"coins 77\ninput_toss_mode 2\ninput_key_vk 75\ninput_gesture "<<value<<'\n';}
            Game migrated(legacy);const auto expected=value<500?MouseGesture::uniform:MouseGesture::slowFast;
            require(migrated.controls.gesture==expected && migrated.coins==77 && migrated.controls.toss==TossControl::both && migrated.controls.key.vk==75,"Old slider migration loses progress/binding or selects the wrong endpoint");
            migrated.dirty=true;require(migrated.save(),"Migrated gesture cannot save");Game again(legacy);require(again.controls.gesture==expected && again.coins==77,"Migrated gesture is not stable after restart");
        }
        for(const auto& entry:std::filesystem::directory_iterator(root))std::filesystem::remove(entry.path());std::filesystem::remove(root);
        std::puts("Two gesture choices: DPI click/save, legacy migration, 30/60/120/240Hz direction/jitter checks, binding isolation, combined toss and shared heavy charging passed.");
    }
    Gdiplus::GdiplusShutdown(graphics);
}
