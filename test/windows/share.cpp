#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
HWND testForeground=nullptr;
int testConfirmation=IDNO,testDialogs=0;UINT dialogFlags=0;
BOOL hiddenShow(HWND,int){return TRUE;}
BOOL hiddenActivate(HWND window){testForeground=window;return TRUE;}
HWND hiddenForeground(){return testForeground;}
int hiddenMessage(HWND,LPCWSTR,LPCWSTR,UINT flags){++testDialogs;dialogFlags=flags;return testConfirmation;}
#define ShowWindow hiddenShow
#define SetForegroundWindow hiddenActivate
#define GetForegroundWindow hiddenForeground
#define MessageBoxW hiddenMessage
#include "platform/windows/main.cpp"
#undef ShowWindow
#undef SetForegroundWindow
#undef GetForegroundWindow
#undef MessageBoxW
#include <cstdio>
#include <cstdlib>
#include <type_traits>

static_assert(!kitchen::debugTools, "Compile this case for the distribution edition");
void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}

int main(){
    Gdiplus::GdiplusStartupInput input;ULONG_PTR graphics=0;
    require(Gdiplus::GdiplusStartup(&graphics,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-share-"+std::to_wstring(GetCurrentProcessId()));
        std::filesystem::create_directories(root);const auto file=root/L"save.txt";
        const auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=shopProc;type.lpszClassName=shopClass;
        require(RegisterClassW(&type)!=0,"Share kitchen registration failed");
        type.lpfnWndProc=toolsProc;type.lpszClassName=toolsClass;
        require(RegisterClassW(&type)!=0,"Share restart class registration failed");
        {
            App app(instance,file);app.session.game.coins=77;app.session.game.progress=24;app.session.game.portions[egg]=12;
            app.session.game.owned|=orangeCat|creamWok|ingredientBit(egg);app.session.game.equipped=app.session.game.owned;
            app.session.game.ownedStaples=app.session.game.selectedStaples=allStaples;
            app.session.game.regionServings[13]=3;app.session.game.claimedRegionRewards=1;app.session.game.aromaBank=9;
            app.session.game.controls.toss=TossControl::both;app.session.game.controls.gesture=MouseGesture::uniform;app.session.game.dirty=true;
            require(app.session.game.save(),"Share test save failed");
            const auto portions=app.session.game.portions;
            HWND shop=CreateWindowExW(0,shopClass,L"Share test",WS_OVERLAPPEDWINDOW,0,0,820,650,nullptr,nullptr,instance,&app);
            require(shop!=nullptr,"Share kitchen cannot open");
            for(float scale:{1.f,2.5f}){
                app.kitchenScale=scale;
                SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(int(150*scale),int(32*scale)));
                require(!app.toolsWindow,"Clicking outside the title opens restart");
                SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(int(50*scale),int(32*scale)));
                const auto tools=app.toolsWindow;wchar_t name[96]{};GetClassNameW(tools,name,96);
                require(tools && std::wstring(name)==toolsClass && GetDlgItem(tools,toolsRestartId),"Share title does not open its separate restart window at high DPI");
                require(!GetDlgItem(tools,502) && GetDlgItem(tools,toolsDescriptionId),"Share restart window exposes coin controls");
                SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(int(50*scale),int(32*scale)));
                require(app.toolsWindow==tools,"Repeated title clicks duplicate restart windows");
                SendMessageW(shop,WM_COMMAND,501,0);SendMessageW(shop,WM_COMMAND,502,0);
                SendMessageW(tools,WM_COMMAND,501,0);SendMessageW(tools,WM_COMMAND,502,0);
                require(app.session.game.coins==77 && testDialogs==0,"Old GM commands can modify the share save");
                testForeground=tools;app.onKey();require(app.session.game.portions==portions && app.session.game.progress==24,"Typing in restart window adds ingredients");
                SendMessageW(tools,WM_KEYDOWN,VK_ESCAPE,0);
                require(!app.toolsWindow && !app.toolsFont,"Restart Escape does not clean up its window/font");
            }
            testForeground=shop;
            require(app.kitchenHasInput(),"Share kitchen no longer owns keyboard input");
            app.onKey();
            require(app.session.game.coins==77 && app.session.game.progress==24 && app.session.game.portions==portions,
                "Disabled GM entry or kitchen typing changed progress");
            app.openTools();const auto tools=app.toolsWindow;
            SendMessageW(GetDlgItem(tools,toolsRestartId),BM_CLICK,0,0);
            Game cancelled(file);
            require(testDialogs==1 && (dialogFlags&MB_DEFBUTTON2) && app.session.game.coins==77 && cancelled.coins==77 && cancelled.regionServings[13]==3 && cancelled.controls.gesture==MouseGesture::uniform,"Cancelling or default confirmation changes share progress");
            testConfirmation=IDYES;SendMessageW(GetDlgItem(tools,toolsRestartId),BM_CLICK,0,0);Game reset(file);
            require(testDialogs==2 && reset.coins==0 && reset.owned==ingredientBit(scallion) && reset.equipped==ingredientBit(scallion),"Confirmed share restart does not restore initial ownership/money");
            require(reset.portions==Portions{} && reset.progress==0 && reset.ownedStaples==1 && reset.selectedStaples==1 && reset.claimedRegionRewards==0 && reset.aromaBank==0,"Share restart leaves cooking, staples or gifts behind");
            require(std::all_of(reset.regionServings.begin(),reset.regionServings.end(),[](int n){return n==0;}) && reset.controls.toss==TossControl::mouse && reset.controls.gesture==MouseGesture::slowFast,"Share restart retains album records or old settings");
            const auto blocked=root/L"blocked";std::filesystem::create_directory(blocked);app.session.game.file=blocked;app.session.game.coins=123;
            require(!(app.controls.tool(kitchen::ToolAction::restart, seconds(), []{return true;})==kitchen::ToolResult::applied) && app.session.game.coins==123,"Failed share restart overwrites live progress");app.session.game.file=file;
            SendMessageW(tools,WM_KEYDOWN,VK_ESCAPE,0);testForeground=shop;
            SendMessageW(shop,WM_KEYDOWN,VK_ESCAPE,0);testForeground=nullptr;
            require(!app.shop && !app.kitchenHasInput(),"Share kitchen cannot close normally");
            const Game saved(file);
            require(saved.coins==0 && saved.progress==0 && saved.portions==Portions{},"Share restart was not persisted");
        }
        UnregisterClassW(shopClass,instance);UnregisterClassW(toolsClass,instance);
        for(const auto& item:std::filesystem::directory_iterator(root))std::filesystem::remove(item.path());std::filesystem::remove(root);
        std::puts("Share build excludes coin GM; restart title hit/DPI, single window, cancel/confirm, input isolation, persisted fresh save and failure handling passed.");
    }
    Gdiplus::GdiplusShutdown(graphics);
}
