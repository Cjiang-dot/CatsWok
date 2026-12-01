#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
// Run the real window procedures against hidden windows and a temporary save.
// Never take focus or show a confirmation dialog on the user's desktop.
HWND testForeground=nullptr;
int testConfirmation=IDNO,testDialogs=0;
BOOL hiddenShow(HWND,int){return TRUE;}
BOOL hiddenActivate(HWND window){testForeground=window;return TRUE;}
HWND hiddenForeground(){return testForeground;}
int hiddenMessage(HWND,LPCWSTR,LPCWSTR,UINT){++testDialogs;return testConfirmation;}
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
static_assert(kitchen::debugTools, "Compile this case for the developer edition");
void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
int main(){
    Gdiplus::GdiplusStartupInput input;ULONG_PTR graphics;
    require(Gdiplus::GdiplusStartup(&graphics,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-GM-"+std::to_wstring(GetCurrentProcessId()));
        std::filesystem::create_directories(root);auto file=root/L"save.txt";
        const auto instance=GetModuleHandleW(nullptr);
        WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=shopProc;type.lpszClassName=shopClass;type.style=CS_DBLCLKS;
        require(RegisterClassW(&type)!=0,"Shop test class registration failed");
        type.lpfnWndProc=toolsProc;type.lpszClassName=toolsClass;type.style=0;
        require(RegisterClassW(&type)!=0,"GM test class registration failed");
        {
            App app(instance,file);app.kitchenScale=2.5f;
            app.session.game.coins=77;app.session.game.progress=67;app.session.game.tosses=2;app.session.game.portions[egg]=84;
            app.session.game.ownedStaples=app.session.game.selectedStaples=allStaples;
            app.session.game.servings[21]=3;app.session.game.firstRecipe[21]=recipeSample(21);
            app.session.game.cosmeticRewards=allCosmeticRewards;app.session.game.secretSpicyUnlocked=true;app.session.game.firstSpicyRecipe[chilli]=24;
            app.session.game.owned=app.session.game.equipped=ingredientBit(scallion)|ingredientBit(egg)|orangeCat;
            app.session.game.heavyQualified=true;app.session.game.heavyWorked=1200;app.session.game.heavyTarget=5000;
            app.session.game.dirty=true;require(app.session.game.save(),"Test save cannot be written");
            const auto shop=CreateWindowExW(0,shopClass,L"GM test kitchen",WS_OVERLAPPEDWINDOW,0,0,820,650,nullptr,nullptr,instance,&app);
            require(shop!=nullptr,"Hidden kitchen cannot be created");
            SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(350,80));
            require(!app.toolsWindow,"Double clicking outside the title opens GM");
            SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(125,80));
            const auto gm=app.toolsWindow;
            require(gm && GetDlgItem(gm,toolsRestartId) && GetDlgItem(gm,toolsCoinsId),"Title double click does not open both GM controls at high DPI");
            SendMessageW(shop,WM_LBUTTONDBLCLK,0,MAKELPARAM(125,80));
            require(app.toolsWindow==gm,"Opening GM again creates a duplicate window");
            const auto portions=app.session.game.portions;const auto owned=app.session.game.owned;
            app.onKey();require(app.session.game.portions==portions && app.session.game.progress==67,"Keyboard input in GM adds cooking ingredients");
            SendMessageW(GetDlgItem(gm,toolsCoinsId),BM_CLICK,0,0);
            Game added(file);
            require(app.session.game.coins==1077 && added.coins==1077 && added.portions==portions && added.owned==owned && added.progress==67 && added.servings[21]==3 && added.heavyWorked==1200,"GM add button fails to persist exactly 1000 or changes other progress");
            wchar_t label[96]{};GetWindowTextW(GetDlgItem(gm,toolsDescriptionId),label,96);
            require(std::wstring(label).find(L"1077")!=std::wstring::npos,"GM balance label does not refresh");
            SendMessageW(GetDlgItem(gm,toolsRestartId),BM_CLICK,0,0);
            require(testDialogs==1 && app.session.game.coins==1077 && app.session.game.servings[21]==3,"Cancelling restart changes the save");
            testConfirmation=IDYES;
            SendMessageW(GetDlgItem(gm,toolsRestartId),BM_CLICK,0,0);
            Game reset(file);
            require(reset.coins==0 && reset.owned==ingredientBit(scallion) && reset.equipped==ingredientBit(scallion) && reset.ownedStaples==1 && reset.selectedStaples==1,"Restart does not restore initial money, equipment and staple ownership");
            require(reset.portions==Portions{} && reset.progress==0 && reset.tosses==0 && reset.cosmeticRewards==0 && !reset.secretSpicyUnlocked && reset.firstSpicyRecipe==Portions{},"Restart keeps old cooking progress or rewards");
            require(std::all_of(reset.servings.begin(),reset.servings.end(),[](int n){return n==0;}) && reset.heavyWorked==0 && reset.heavyTarget==0 && !reset.heavyQualified && !app.session.motion.isHeavy() && app.session.motion.toppings.count==0,"Restart keeps old album or heavy-pot state");
            require(reset.economyVersion==3 && reset.scale==100 && !reset.paused && app.controls.kitchen.scroll==0,"Restart does not use current new-game defaults");
            app.session.game.coins=std::numeric_limits<std::int64_t>::max()-500;
            require((app.controls.tool(kitchen::ToolAction::addCoins, seconds(), []{return false;})==kitchen::ToolResult::applied) && app.session.game.coins==std::numeric_limits<std::int64_t>::max(),"GM addition overflows the balance");
            auto blocked=root/L"blocked";std::filesystem::create_directory(blocked);app.session.game.file=blocked;app.session.game.coins=123;
            require(!(app.controls.tool(kitchen::ToolAction::addCoins, seconds(), []{return false;})==kitchen::ToolResult::applied) && app.session.game.coins==123,"A failed GM save silently changes money");
            require(!(app.controls.tool(kitchen::ToolAction::restart, seconds(), []{return true;})==kitchen::ToolResult::applied) && app.session.game.coins==123,"A failed reset overwrites live progress");
            app.session.game.file=file;
            DestroyWindow(shop);require(!app.toolsWindow && !app.shop && !app.toolsFont,"Closing the kitchen leaves its GM window or font alive");
        }
        UnregisterClassW(toolsClass,instance);UnregisterClassW(shopClass,instance);
        for(const auto& item:std::filesystem::directory_iterator(root))std::filesystem::remove(item.path());std::filesystem::remove(root);
        std::puts("GM title hit test, single window, persisted +1000, reset confirmation, fresh save, input isolation and failure handling passed.");
    }
    Gdiplus::GdiplusShutdown(graphics);
}
