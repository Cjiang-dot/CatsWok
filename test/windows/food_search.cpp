#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
HWND testForeground=nullptr;
HWND hiddenForeground(){return testForeground;}
#define GetForegroundWindow hiddenForeground
#include "platform/windows/main.cpp"
#undef GetForegroundWindow
#include <cstdio>
#include <cstdlib>
#include "../fixture_content.h"
void require(bool ok,const char* why){if(!ok){std::fprintf(stderr,"%s\n",why);std::exit(1);}}
RAWINPUT key(unsigned vk,unsigned scan){RAWINPUT raw{};raw.header.hDevice=reinterpret_cast<HANDLE>(1);raw.data.keyboard.VKey=USHORT(vk);raw.data.keyboard.MakeCode=USHORT(scan);return raw;}
int main(){
    i18n::selectLanguages({"zh-CN"});
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;require(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        const auto root=std::filesystem::temp_directory_path()/(L"CatKitchen-search-"+std::to_wstring(GetCurrentProcessId()));std::filesystem::create_directories(root);
        const auto instance=GetModuleHandleW(nullptr);WNDCLASSW type{};type.hInstance=instance;type.lpfnWndProc=shopProc;type.lpszClassName=shopClass;
        require(RegisterClassW(&type)!=0,"Search kitchen registration failed");
        {
            App app(instance,root/L"save.txt");app.session.game.coins=200;app.session.game.controls.toss=TossControl::both;
            const auto shop=CreateWindowExW(0,shopClass,L"Hidden search test",WS_POPUP|WS_CLIPCHILDREN,0,0,820,650,nullptr,nullptr,instance,&app);require(shop!=nullptr,"Search kitchen failed");
            testForeground=shop;app.controls.kitchen.setTab(app.session.game,2);app.kitchenChanged(false);
            auto edit=app.ingredientSearch;require(edit && app.searchFont,"Food tab does not create a native text input");
            require(app.controls.kitchen.entries(app.session.game).size()==20,"Empty search hides ingredients");
            for(float scale:{1.f,2.5f}){
                app.kitchenScale=scale;SetWindowPos(shop,nullptr,0,0,int(820*scale),int(650*scale),SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);app.updateShop();
                RECT rect{};GetWindowRect(edit,&rect);MapWindowPoints(nullptr,shop,reinterpret_cast<POINT*>(&rect),2);
                require(std::abs(rect.left-int(118*scale))<=1 && std::abs(rect.top-int(184*scale))<=1 && rect.bottom<int(app.controls.kitchen.top(app.session.game)*scale),"Search control overlaps filters/cards at high DPI");
                app.controls.kitchen.scroll=500;app.kitchenScroll.jump(500);SetWindowTextW(edit,L"肉");
                require(app.controls.kitchen.entries(app.session.game).size()==3 && app.controls.kitchen.scroll==0 && app.kitchenScroll.position==0,"Typing does not filter three meats or reset scroll");
                SetWindowTextW(edit,L"虾");auto entries=app.controls.kitchen.entries(app.session.game);
                require(entries.size()==1 && entries[0].id==fixture::food("shrimp"),"Substring search selects the wrong item");
                SendMessageW(edit,WM_KEYDOWN,VK_ESCAPE,0);require(app.controls.kitchen.foodSearch.empty() && app.controls.kitchen.entries(app.session.game).size()==20,"Escape does not clear search");
            }
            app.kitchenScale=1;SetWindowPos(shop,nullptr,0,0,820,650,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
            SendMessageW(edit,WM_CHAR,L'虾',1);require(app.controls.kitchen.foodSearch==L"虾" && app.controls.kitchen.entries(app.session.game).size()==1,"Native Chinese character input does not update results");
            const auto portions=app.session.game.portions;app.onKeyboard(key(VK_SPACE,0x39));app.onKeyboard(key('R',0x13));
            require(app.session.game.portions==portions && app.session.game.progress==0 && app.session.motion.tossSerial==0,"Typing a search also seasons or tosses food");
            SendMessageW(edit,WM_KEYDOWN,VK_RETURN,0);require(app.session.game.coins==200,"Enter in search buys a food card");
            app.controls.kitchen.foodGroup=0;app.updateShop();require(app.controls.kitchen.entries(app.session.game).empty(),"Search bypasses the selected vegetable category");
            app.controls.kitchen.foodGroup=-1;app.updateShop();SetWindowTextW(edit,L"　 虾  ");require(app.controls.kitchen.entries(app.session.game).size()==1,"Search does not trim surrounding spaces");
            const auto card=app.controls.kitchen.card(app.session.game,0,820);
            SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(card.X+card.Width-70),int(card.Y+card.Height-20)));
            require((app.session.game.inventory.owned[app.session.game.foodHandle(fixture::food("shrimp"))]) && app.session.game.coins==100 && !(app.session.game.inventory.owned[app.session.game.foodHandle(fixture::food("egg"))]),"Buying a filtered result purchases the wrong catalog item");
            SetWindowTextW(edit,L"不存在的食材");require(app.controls.kitchen.entries(app.session.game).empty() && app.controls.kitchen.maximum(app.session.game,650)==0,"No-result search leaves old cards/scroll bounds");
            SendMessageW(shop,WM_KEYDOWN,VK_SPACE,0);require(app.session.game.coins==100,"An empty search result activates a stale item");
            const auto clear=backkitchen::UI::clearSearchBox(820);SendMessageW(shop,WM_LBUTTONUP,0,MAKELPARAM(int(clear.X+20),int(clear.Y+15)));
            wchar_t text[81]{};GetWindowTextW(edit,text,81);require(app.controls.kitchen.entries(app.session.game).size()==20 && text[0]==0,"Clear button does not synchronize native text and list");
            SetWindowTextW(edit,L"腊肠");require(app.controls.kitchen.entries(app.session.game).size()==2,"Partial search does not include sliced/diced variants");
            app.controls.kitchen.setTab(app.session.game,1);app.kitchenChanged(false);require(!(GetWindowLongPtrW(edit,GWL_STYLE)&WS_VISIBLE) && app.controls.kitchen.entries(app.session.game).size()==18,"Food search leaks into seasoning tab");
            app.controls.kitchen.setTab(app.session.game,2);app.kitchenChanged(false);require((GetWindowLongPtrW(edit,GWL_STYLE)&WS_VISIBLE) && app.controls.kitchen.entries(app.session.game).size()==2,"Returning to food loses current search");
            i18n::selectLanguages({"en-US"});
            require(app.session.reload({}),"Reload localized plugin catalogs");
            app.controls.kitchen.setTab(app.session.game,2);
            app.controls.kitchen.foodGroup=-1;
            app.controls.kitchen.search(L" sHrImP ");
            const auto english=app.controls.kitchen.entries(app.session.game);
            require(english.size()==1 && english.front().id==fixture::food("shrimp"),"Mixed-case English ingredient search");
            i18n::selectLanguages({"zh-CN"});
            app.controls.kitchen.search(L"");
            app.controls.kitchen.setTab(app.session.game,1);
            fixture::showAll(app.session.game);
            app.kitchenChanged(false);
            const int seasoning=app.controls.kitchen.entries(app.session.game).front().id;
            const auto heldCard=app.controls.kitchen.card(app.session.game,0,820);
            const LPARAM spot=MAKELPARAM(int(heldCard.X+20),int(heldCard.Y+23));
            SendMessageW(shop,WM_LBUTTONDOWN,MK_LBUTTON,spot);
            require(app.controls.kitchen.heldTray==seasoning,"Native mouse-down ignored the batch gesture");
            require(app.controls.kitchen.tickTrayHold(app.session.game,seconds()+.6),"Native long press did not enter batch mode");
            const auto across=app.controls.kitchen.card(app.session.game,4,820);
            const LPARAM acrossSpot=MAKELPARAM(int(across.X+20),int(across.Y+23));
            const auto shown=app.session.game.inventory.shownIds;
            SendMessageW(shop,WM_MOUSEMOVE,MK_LBUTTON,acrossSpot);
            SendMessageW(shop,WM_LBUTTONUP,0,acrossSpot);
            require(app.controls.kitchen.traySelection.size()==3 && app.session.game.inventory.shownIds==shown,
                    "The native drag skipped cards or changed the displayed trays before confirmation");
            SendMessageW(shop,WM_KEYDOWN,VK_ESCAPE,0);
            require(app.shop==shop && !app.controls.kitchen.trayBatch,"Escape closes the shop instead of canceling batch mode");
            SendMessageW(shop,WM_LBUTTONDOWN,MK_LBUTTON,spot);
            SendMessageW(shop,WM_LBUTTONUP,0,spot);
            require(!app.session.game.displayed(seasoning),"Native short press does not toggle the tray");
            app.controls.kitchen.openTrayEditor(app.session.game);
            const art::TrayLayout layout(app.session.game);
            const auto board=backkitchen::UI::trayBoard(layout,820,app.session.game);
            const int front=layout.order.back();
            const auto center=layout.trays[front].center;
            const LPARAM trayPoint=MAKELPARAM(int(board.x+center.x*board.scale),int(board.y+center.y*board.scale));
            SendMessageW(shop,WM_RBUTTONUP,0,trayPoint);
            require(app.controls.kitchen.selectedTrays.count(front)==1,"Native right click does not add a tray in the layout editor");
            SendMessageW(shop,WM_RBUTTONUP,0,trayPoint);
            require(app.controls.kitchen.selectedTrays.empty(),"Native right click does not remove a selected tray");
            DestroyWindow(shop);testForeground=nullptr;require(!app.ingredientSearch && !app.searchFont,"Closing kitchen leaks search control/font");
        }
        UnregisterClassW(shopClass,instance);for(const auto& file:std::filesystem::directory_iterator(root))std::filesystem::remove(file.path());std::filesystem::remove(root);
    }
    Gdiplus::GdiplusShutdown(token);std::puts("Food search: native Chinese input, substrings, category combination, whitespace, filtered purchase, empty/clear/Escape, DPI, input isolation and cleanup passed.");
}
