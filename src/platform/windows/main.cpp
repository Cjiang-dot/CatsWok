#include "core/messages.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <chrono>
#include <set>
#include <map>
#include "scene/desktop_controls.h"
#include "core/save_location.h"
#include "scene/pet_view.h"
#include "kitchen_render.h"
#include "login_startup.h"
#include "path_coverage.h"
#include "app_icon.h"

namespace {
constexpr auto appName = msg::appTitle;
constexpr wchar_t petClass[] = L"CatsWok.Pet";
constexpr wchar_t shopClass[] = L"CatsWok.Shop";
constexpr wchar_t toolsClass[] = L"CatsWok.PlayerTools";
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT shopId = 201, pauseId = 202, passthroughId = 203, resetId = 204, quitId = 205;
constexpr UINT licenseId = 206, newGameId = 207, launchAtLoginId = 208, scaleId = 400;
constexpr UINT obsModeId = 410, obsCopyId = 413;
constexpr UINT trayLayoutId = 414;
constexpr UINT toolsRestartId = kitchen::debugTools ? 501 : 504;
constexpr UINT toolsCoinsId = 502, toolsDescriptionId = 503;
constexpr UINT_PTR kitchenScrollTimer=2;
constexpr UINT ingredientSearchId=601;
LRESULT CALLBACK ingredientSearchProc(HWND,UINT,WPARAM,LPARAM);
using kitchen::windowScales;

HICON appIcon(HINSTANCE instance,int widthMetric,int heightMetric) {
    const auto icon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(CATSWOK_ICON),IMAGE_ICON,
        GetSystemMetrics(widthMetric),GetSystemMetrics(heightMetric),LR_SHARED));
    return icon?icon:LoadIconW(nullptr,IDI_APPLICATION);
}

using Clock = std::chrono::steady_clock;
const auto started = Clock::now();

double seconds() {
    return std::chrono::duration<double>(Clock::now() - started).count();
}

std::filesystem::path knownFolder(REFKNOWNFOLDERID id, DWORD flags) {
    PWSTR value = nullptr;
    const HRESULT result = SHGetKnownFolderPath(id, flags, nullptr, &value);
    std::filesystem::path path;
    if (SUCCEEDED(result) && value) path = value;
    CoTaskMemFree(value);
    return path;
}

player_files::Location saveLocation() {
    if (const auto* dir = _wgetenv(L"CATSWOK_DATA_DIR"); dir && *dir)
        return {std::filesystem::absolute(dir)};
    auto games = knownFolder(FOLDERID_SavedGames, KF_FLAG_CREATE);
    if (games.empty()) throw std::runtime_error(msg::savedGamesUnavailable.utf8());
    return {games / L"CatsWok"};
}

struct Surface {
    art::SceneLayout scene;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    void* pixels = nullptr;
    SIZE size{};
    std::vector<BYTE> coverageSamples;
    art::TrayLayer trayLayer;
    ~Surface() {
        clear();
        if (dc) DeleteDC(dc);
    }

    void clear() {
        if (!bitmap) return;
        SelectObject(dc, previous);
        DeleteObject(bitmap);
        bitmap = nullptr;
        pixels = nullptr;
        coverageSamples.clear();
    }

    bool resize(int width, int height) {
        if (bitmap && width == size.cx && height == size.cy) return true;
        clear();
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        if (!dc) dc = CreateCompatibleDC(nullptr);
        if (!dc) return false;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!bitmap) return false;
        previous = SelectObject(dc, bitmap);
        size = {width, height};
        return true;
    }

    art::PetViewport viewport() const {
        return {scene, float(size.cx), float(size.cy)};
    }
    void draw(const Game& game,const art::Motion& motion,art::NoodleVisuals& noodles,int hovered=-1) {
        auto* output = static_cast<BYTE*>(pixels);
        auto* raster = output;
        int density = 1;
        const auto pixelCount = std::size_t(size.cx) * size.cy;
        constexpr std::size_t maxCoveragePixels = 4 * 1024 * 1024;
        if (windraw::needsSoftwareCoverage() && pixelCount <= maxCoveragePixels) {
            try {
                coverageSamples.resize(pixelCount * 16);
                raster = coverageSamples.data();
                density = 2;
            } catch(const std::bad_alloc&) {
                // Draw at the original density if the extra raster cannot be allocated.
            }
        }
        const int width = size.cx * density, height = size.cy * density;
        {
            Gdiplus::Bitmap image(width, height, width * 4, PixelFormat32bppPARGB, raster);
            Gdiplus::Graphics graphics(&image);
            graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
            if (density == 2) graphics.ScaleTransform(2.f, 2.f);
            viewport().draw(graphics, game, motion, noodles, hovered, &trayLayer, width, height);
            graphics.Flush(Gdiplus::FlushIntentionSync);
        }
        if (density == 2) windraw::resolveCoverage2x(raster, output, size.cx, size.cy);
    }
};

INT_PTR CALLBACK licenseDialog(HWND window,UINT message,WPARAM param,LPARAM data) {
    constexpr int textId=101;
    if(message==WM_INITDIALOG) {
        SetWindowTextW(window,msg::openSourceLicenses.wide());
        std::wstring body;
        for(auto c:embedded_fonts::notices()){if(c==L'\n')body+=L'\r';body+=c;}
        RECT area{};
        GetClientRect(window,&area);
        auto text=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",body.c_str(),WS_CHILD|WS_VISIBLE|WS_TABSTOP|
            WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,0,0,area.right,area.bottom,window,
            reinterpret_cast<HMENU>(INT_PTR(textId)),GetModuleHandleW(nullptr),nullptr);
        SendMessageW(text,WM_SETFONT,WPARAM(data),TRUE);
        return TRUE;
    }
    if(message==WM_SIZE){
        MoveWindow(GetDlgItem(window,textId),0,0,LOWORD(data),HIWORD(data),TRUE);
        return TRUE;
    }
    if(message==WM_CLOSE || (message==WM_COMMAND && (LOWORD(param)==IDCANCEL || LOWORD(param)==IDOK))){
        EndDialog(window,0);
        return TRUE;
    }
    return FALSE;
}

struct App {
    explicit App(HINSTANCE instance, std::filesystem::path path)
        : instance(instance), session(std::move(path)) {
        session.startClock(seconds());
        font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_font::nativeName(msg::searchIngredients.wide()));
        titleFont = CreateFontW(-26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_font::nativeName(msg::searchIngredients.wide()));
    }

    ~App() {
        stopKitchenScroll();
        if (font) DeleteObject(font);
        if (titleFont) DeleteObject(titleFont);
        if (toolsFont) DeleteObject(toolsFont);
        if (searchFont) DeleteObject(searchFont);
        if (searchBrush) DeleteObject(searchBrush);
        if (shopBrush) DeleteObject(shopBrush);
    }

    HINSTANCE instance;
    kitchen::Session session;
    Surface surface;
    Surface obsSurface;
    art::NoodleVisuals noodles;
    art::PetWindowLayout windowLayout;
    art::ObsViewport obsViewport;
    bool sceneReady = false;
    HWND pet = nullptr, shop = nullptr, toolsWindow = nullptr;
    HWND ingredientSearch=nullptr;
    WNDPROC originalSearchProc=nullptr;
    HFONT searchFont=nullptr;
    float searchFontScale=0;
    HBRUSH searchBrush=CreateSolidBrush(RGB(255,252,242));
    desktop::Controls controls{session};
    backkitchen::PageCache kitchenCache;
    backkitchen::ScrollAnimation kitchenScroll;
    backkitchen::AnimationClock kitchenClock;
    bool kitchenScrolling=false;
    double kitchenScrollTime=0;
    float kitchenScale=1;
    HFONT font = nullptr, titleFont = nullptr, toolsFont = nullptr;
    HBRUSH shopBrush = CreateSolidBrush(RGB(255, 245, 226));
    NOTIFYICONDATAW tray{};
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    bool passThrough = false, trayReady = false, rawReady = false,menuOpen=false;
    bool dragging = false;
    POINT dragStart{}, windowStart{};
    POINT pointer{};
    bool havePointer = false;
    std::set<desktop::Controls::KeyId> pressed;
    std::map<std::uintptr_t,unsigned> mouseHeld;

    static TossKey windowKey(WPARAM key, LPARAM data) {
        unsigned scan=unsigned((data>>16)&255), flags=(data&(LPARAM(1)<<24))?RI_KEY_E0:0;
        unsigned vk=unsigned(key);
        if(vk==VK_PROCESSKEY && scan)vk=MapVirtualKeyW(scan|((flags&RI_KEY_E0)?0xE000:0),MAPVK_VSC_TO_VK_EX);
        if(vk==VK_PROCESSKEY || vk==VK_PACKET)vk=0;
        if(vk==VK_PAUSE){scan=0;flags=RI_KEY_E1;}
        return {vk,scan,flags};
    }

    bool kitchenHasInput() const{
        if(menuOpen)return true;
        if(!shop && !toolsWindow)return false;
        for(HWND window=GetForegroundWindow();window;window=GetWindow(window,GW_OWNER))
            if((shop && window==shop) || (toolsWindow && window==toolsWindow))return true;
        return false;
    }
    desktop::Focus keyFocus() const {
        if(menuOpen || dragging)return desktop::Focus::menu;
        if(!kitchenHasInput())return desktop::Focus::play;
        if(shop && GetForegroundWindow()==shop) {
            if(ingredientSearch && GetFocus()==ingredientSearch)return desktop::Focus::textField;
            return desktop::Focus::kitchen;
        }
        return desktop::Focus::menu;
    }
    bool mouseMotionBlocked(POINT point) const {
        if(menuOpen || dragging || controls.kitchen.capturingKey || controls.kitchen.trayMode(session.game))return true;
        if(kitchenHasInput() && GetForegroundWindow()!=shop)return true;
        HWND over=WindowFromPoint(point),root=over?GetAncestor(over,GA_ROOT):nullptr;
        return (shop && (over==shop || root==shop)) || (toolsWindow && (over==toolsWindow || root==toolsWindow));
    }
    void updateTools(){
        if(toolsWindow) SetWindowTextW(GetDlgItem(toolsWindow,toolsDescriptionId),
                                      desktop::tools::description(session.game).c_str());
    }
    void performTool(kitchen::ToolAction action) {
        HWND owner=toolsWindow?toolsWindow:(shop?shop:pet);
        const auto result=controls.tool(action,seconds(),[&] {
            return MessageBoxW(owner,desktop::tools::confirmMessage,desktop::tools::confirmTitle,
                               MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES;
        });
        if(result==kitchen::ToolResult::saveFailed)
            MessageBoxW(owner,desktop::tools::saveError,desktop::tools::title,MB_OK|MB_ICONERROR);
        if(result!=kitchen::ToolResult::applied)return;
        if(action==kitchen::ToolAction::restart) {
            noodles={};pressed.clear();mouseHeld.clear();havePointer=false;dragging=false;
            stopKitchenScroll();kitchenScroll.jump(0);
            if(passThrough)togglePassThrough();
            setObsMode(session.game.obsMode);
            place(true);
        }
        updateShop();updateTools();
    }

    SIZE kitchenClient() const {
        RECT r{};if(shop)GetClientRect(shop,&r);
        return {LONG(std::lround(r.right/kitchenScale)),LONG(std::lround(r.bottom/kitchenScale))};
    }
    void updateIngredientSearch(){
        if(!shop)return;
        if(session.game.kitchenTab!=2){if(ingredientSearch){if(GetFocus()==ingredientSearch)SetFocus(shop);ShowWindow(ingredientSearch,SW_HIDE);}return;}
        if(!ingredientSearch){
            ingredientSearch=child(shop,L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,0,0,1,1,ingredientSearchId);
            if(!ingredientSearch)return;
            SetWindowLongPtrW(ingredientSearch,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(this));
            originalSearchProc=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(ingredientSearch,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(ingredientSearchProc)));
            SendMessageW(ingredientSearch,EM_SETLIMITTEXT,80,0);
            SendMessageW(ingredientSearch,0x1501,TRUE,reinterpret_cast<LPARAM>(msg::enterAnIngredientName.wide())); // EM_SETCUEBANNER, supported since Vista.
        }
        if(searchFontScale!=kitchenScale){
            auto next=CreateFontW(-int(std::lround(14*kitchenScale)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,ui_font::nativeName(msg::searchIngredients.wide()));
            if(next){SendMessageW(ingredientSearch,WM_SETFONT,reinterpret_cast<WPARAM>(next),TRUE);if(searchFont)DeleteObject(searchFont);searchFont=next;searchFontScale=kitchenScale;}
        }
        wchar_t current[81]{};GetWindowTextW(ingredientSearch,current,81);
        if(controls.kitchen.foodSearch!=current)SetWindowTextW(ingredientSearch,controls.kitchen.foodSearch.c_str());
        const auto box=backkitchen::UI::searchBox(kitchenClient().cx);
        SetWindowPos(ingredientSearch,nullptr,int(std::lround((box.X+8)*kitchenScale)),int(std::lround(184*kitchenScale)),int(std::lround((box.Width-16)*kitchenScale)),int(std::lround(23*kitchenScale)),SWP_NOZORDER|SWP_NOACTIVATE);
        ShowWindow(ingredientSearch,SW_SHOWNOACTIVATE);
    }
    void releaseIngredientSearch(){
        if(ingredientSearch){DestroyWindow(ingredientSearch);ingredientSearch=nullptr;}
        if(searchFont){DeleteObject(searchFont);searchFont=nullptr;}searchFontScale=0;
    }
    void updateShop(){
        if(!shop)return;
        updateIngredientSearch();
        const auto client=kitchenClient();controls.kitchen.constrain(session.game,client.cy);
        kitchenScroll.constrain(controls.kitchen.maximum(session.game,client.cy));
        if(!kitchenScrolling && std::lround(kitchenScroll.position)!=controls.kitchen.scroll)kitchenScroll.jump(controls.kitchen.scroll);
        const int page=std::max(1,int(client.cy-48-controls.kitchen.top(session.game)));
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
        info.nMin=0;info.nMax=controls.kitchen.maximum(session.game,client.cy)+page-1;
        info.nPage=UINT(page);info.nPos=controls.kitchen.scroll;SetScrollInfo(shop,SB_VERT,&info,TRUE);
        InvalidateRect(shop,nullptr,FALSE);
    }
    void drawShop(HDC dc){
        RECT r{};GetClientRect(shop,&r);
        if(r.right<=0 || r.bottom<=0)return;
        if(kitchenCache.draw(dc,controls.kitchen,session.game,r.right,r.bottom,kitchenScale,kitchenScroll.position))return;
        Gdiplus::Bitmap image(r.right,r.bottom,PixelFormat32bppPARGB);
        const auto client=kitchenClient();
        {Gdiplus::Graphics graph(&image);graph.ScaleTransform(kitchenScale,kitchenScale);controls.kitchen.paint(graph,session.game,client.cx,client.cy);}
        Gdiplus::Graphics graph(dc);graph.SetPageUnit(Gdiplus::UnitPixel);graph.DrawImage(&image,0,0,r.right,r.bottom);
    }
    void invalidateTrayOverlay(){
        if(!shop)return;
        const auto client=kitchenClient();
        const auto area=controls.kitchen.trayOverlayBounds(session.game,client.cx,client.cy);
        constexpr int pad=6;
        RECT invalid{
            LONG(std::lround(area.X*kitchenScale))-pad,
            LONG(std::lround(area.Y*kitchenScale))-pad,
            LONG(std::lround((area.X+area.Width)*kitchenScale))+pad,
            LONG(std::lround((area.Y+area.Height)*kitchenScale))+pad};
        InvalidateRect(shop,&invalid,FALSE);
    }
    void stopKitchenScroll(){
        if(shop)KillTimer(shop,kitchenScrollTimer);
        kitchenClock.end();kitchenScrolling=false;
        kitchenScroll.target=kitchenScroll.position;
    }
    void jumpKitchenScroll(double value){
        stopKitchenScroll();
        const auto client=kitchenClient();
        kitchenScroll.jump(std::clamp(value,0.0,double(controls.kitchen.maximum(session.game,client.cy))));
        controls.kitchen.scroll=int(std::lround(kitchenScroll.position));
        updateShop();if(shop)UpdateWindow(shop);
    }
    void queueKitchenScroll(double amount){
        if(!shop)return;
        const auto client=kitchenClient();
        if(!kitchenScrolling && std::lround(kitchenScroll.position)!=controls.kitchen.scroll)kitchenScroll.jump(controls.kitchen.scroll);
        const int limit=controls.kitchen.maximum(session.game,client.cy);
        kitchenScroll.constrain(limit);kitchenScroll.add(amount,limit);
        if(!kitchenScroll.active())return;
        if(!kitchenScrolling){
            kitchenClock.begin();kitchenScrollTime=seconds();
            kitchenScrolling=SetTimer(shop,kitchenScrollTimer,10,nullptr)!=0;
            if(!kitchenScrolling){const double target=kitchenScroll.target;jumpKitchenScroll(target);}
        }
    }
    void advanceKitchenScroll(double now){
        if(!shop || !kitchenScrolling)return;
        const auto client=kitchenClient();kitchenScroll.constrain(controls.kitchen.maximum(session.game,client.cy));
        const bool moved=kitchenScroll.step(now-kitchenScrollTime);kitchenScrollTime=now;
        controls.kitchen.scroll=int(std::lround(kitchenScroll.position));
        SCROLLINFO info{sizeof(info),SIF_POS};info.nPos=controls.kitchen.scroll;SetScrollInfo(shop,SB_VERT,&info,TRUE);
        if(moved){
            RECT area{};GetClientRect(shop,&area);
            area.top=LONG(std::lround((controls.kitchen.top(session.game)-1)*kitchenScale));
            area.bottom=LONG(std::lround((client.cy-48)*kitchenScale));
            InvalidateRect(shop,&area,FALSE);UpdateWindow(shop);
        }
        if(!kitchenScroll.active())stopKitchenScroll();
    }
    void kitchenChanged(bool changed=true){
        stopKitchenScroll();kitchenScroll.jump(controls.kitchen.scroll);
        if(changed)place();
        updateShop();
    }

    void prefer(int id){
        if(controls.kitchen.trayMode(session.game))return;
        if(session.preferIngredient(id)){updateShop();render();}
    }
    void tick(double now) {
        const bool batchBefore=controls.kitchen.trayBatch;
        const auto settlesBefore=controls.kitchen.traySettles.size();
        const bool effects=shop && controls.kitchen.tickTrayEffects(session.game,now);
        if(effects){
            if(batchBefore!=controls.kitchen.trayBatch || settlesBefore!=controls.kitchen.traySettles.size())updateShop();
            else invalidateTrayOverlay();
        }
        if (dragging) {
            if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) moveDrag();
            else finishDrag();
        }
        kitchen::FrameInput input;
        POINT current{};
        const bool sampled = GetCursorPos(&current) != FALSE;
        if (sampled) {
            const art::PetViewport viewport{surface.scene,float(surface.scene.width*session.game.scale/100),
                                                        float(surface.scene.height*session.game.scale/100)};
            input.gazeFromEyes = viewport.gaze(float(current.x)-session.game.x,float(current.y)-session.game.y);
            if (havePointer && !dragging && !mouseMotionBlocked(current))
                input.pointerDelta = {float(current.x-pointer.x),float(current.y-pointer.y)};
        }
        input.tossKeyHeld = controls.holdingToss(keyFocus());
        if (session.step(now, input)) {
            updateShop();
            updateTools();
        }
        pointer = current;
        havePointer = sampled;
        render();
        if (session.obs.hasClients()) {
            const auto viewport=obsViewport.update(session.game);
            obsSurface.scene=viewport.scene;
            if(obsSurface.resize(int(viewport.width),int(viewport.height))){
                obsSurface.draw(session.game,session.motion,noodles);
                session.obs.publishPremultipliedBGRA(static_cast<const std::uint8_t*>(obsSurface.pixels),
                    obsSurface.size.cx,obsSurface.size.cy,obsSurface.size.cx*4);
            }
        }
    }

    void syncScene(){
        const auto next=windowLayout.update(session.game,session.motion);
        if(sceneReady && (next.offsetX!=surface.scene.offsetX || next.offsetY!=surface.scene.offsetY) && session.game.x!=INT_MIN){
            const int shift=int(std::lround((surface.scene.offsetX-next.offsetX)*session.game.scale/100.f));
            const int dy=int(std::lround((surface.scene.offsetY-next.offsetY)*session.game.scale/100.f));
            session.setWindowPosition(session.game.x+shift,session.game.y+dy);
        }
        surface.scene=next;
        sceneReady=true;
    }
    void render() {
        syncScene();
        if (session.game.obsMode == kitchen::ObsMode::only) return;
        int width=surface.scene.width*session.game.scale/100;
        int height=surface.scene.height*session.game.scale/100;
        if (!surface.resize(width, height)) return;
        int hovered=-1;
        if(havePointer && !dragging && !passThrough){
            hovered=surface.viewport().ingredientAt(session.game,float(pointer.x)-session.game.x,float(pointer.y)-session.game.y);
            if(hovered>=0 && WindowFromPoint(pointer)!=pet)hovered=-1;
        }
        surface.draw(session.game,session.motion,noodles,hovered);
        POINT position{session.game.x, session.game.y}, origin{};
        BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
        UpdateLayeredWindow(pet, nullptr, &position, &surface.size, surface.dc, &origin, 0, &blend, ULW_ALPHA);
    }

    void place(bool reset = false) {
        syncScene();
        int width=surface.scene.width*session.game.scale/100;
        int height=surface.scene.height*session.game.scale/100;
        RECT work{};
        if (reset || session.game.x == INT_MIN || session.game.y == INT_MIN) {
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
            session.setWindowPosition(work.right - width - 14, work.bottom - height + 2);
        } else {
            POINT middle{session.game.x + width / 2, session.game.y + height / 2};
            MONITORINFO monitor{sizeof(monitor)};
            if (GetMonitorInfoW(MonitorFromPoint(middle, MONITOR_DEFAULTTONEAREST), &monitor)) {
                work = monitor.rcWork;
                session.setWindowPosition(
                    std::clamp(session.game.x, int(work.left), std::max(int(work.left), int(work.right) - width)),
                    std::clamp(session.game.y, int(work.top), std::max(int(work.top), int(work.bottom) - height)));
            }
        }
        render();
    }

    void moveDrag() {
        POINT point{};
        GetCursorPos(&point);
        session.setWindowPosition(windowStart.x + point.x - dragStart.x, windowStart.y + point.y - dragStart.y);
    }

    void finishDrag() {
        dragging = false;
        place();
        session.game.save();
    }

    void onKey(TossKey key={0,0,0}, std::uintptr_t device=0) {
        if(!havePointer)havePointer=GetCursorPos(&pointer)!=FALSE;
        controls.playKey(key,device,keyFocus(),seconds());
    }

    void onKeyboard(const RAWINPUT& input) {
        const auto& raw = input.data.keyboard;
        if (raw.VKey == 0 || raw.VKey >= 255 || raw.MakeCode == KEYBOARD_OVERRUN_MAKE_CODE) return;
        const auto device=reinterpret_cast<std::uintptr_t>(input.header.hDevice);
        const TossKey key{raw.VKey,raw.MakeCode,unsigned(raw.Flags & (RI_KEY_E0 | RI_KEY_E1))};
        const auto id=desktop::Controls::identity(key,device);
        if(raw.Flags & RI_KEY_BREAK){pressed.erase(id);controls.release(key,device);return;}
        if(pressed.insert(id).second)onKey(key,device);
    }
    void mouseButtons(std::uintptr_t device,USHORT flags,bool blocked){
        auto& held=mouseHeld[device];
        const USHORT down[]={RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_DOWN};
        const USHORT up[]={RI_MOUSE_LEFT_BUTTON_UP,RI_MOUSE_RIGHT_BUTTON_UP,RI_MOUSE_MIDDLE_BUTTON_UP};
        for(unsigned n=0;n<3;++n){const unsigned bit=1u<<n;
            if(flags&down[n]){const bool fresh=(held&bit)==0;held|=bit;if(fresh)controls.mouseButton(bit,blocked?desktop::Focus::menu:keyFocus(),seconds());}
            if(flags&up[n])held&=~bit;
        }
        if(!held)mouseHeld.erase(device);
    }
    void onMouse(const RAWINPUT& input){
        const USHORT flags=input.data.mouse.usButtonFlags;if(!(flags&0x3f))return;
        bool blocked=kitchenHasInput() || dragging;
        POINT point{};if(GetCursorPos(&point)){DWORD process=0;GetWindowThreadProcessId(WindowFromPoint(point),&process);blocked|=process==GetCurrentProcessId();}
        mouseButtons(reinterpret_cast<std::uintptr_t>(input.header.hDevice),flags,blocked);
    }

    void onRaw(HRAWINPUT handle) {
        RAWINPUT input{};
        UINT size = sizeof(input);
        UINT read = GetRawInputData(handle, RID_INPUT, &input, &size, sizeof(RAWINPUTHEADER));
        if (read != UINT(-1) && read >= sizeof(RAWINPUTHEADER) + sizeof(RAWKEYBOARD) &&
            input.header.dwType == RIM_TYPEKEYBOARD) onKeyboard(input);
        else if(read!=UINT(-1) && read>=sizeof(RAWINPUTHEADER)+sizeof(RAWMOUSE) && input.header.dwType==RIM_TYPEMOUSE)onMouse(input);
    }

    void addTray() {
        tray.cbSize = sizeof(tray);
        tray.hWnd = pet;
        tray.uID = 1;
        tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        tray.uCallbackMessage = trayMessage;
        tray.hIcon = appIcon(instance,SM_CXSMICON,SM_CYSMICON);
        lstrcpynW(tray.szTip, appName, int(std::size(tray.szTip)));
        trayReady = Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
        if (!trayReady && passThrough) togglePassThrough();
    }

    void togglePassThrough() {
        passThrough = !passThrough && trayReady;
        LONG_PTR style = GetWindowLongPtrW(pet, GWL_EXSTYLE);
        SetWindowLongPtrW(pet, GWL_EXSTYLE, passThrough ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT);
    }

    void setObsMode(kitchen::ObsMode mode) {
        const bool ready=session.setObsMode(mode,trayReady);
        if (session.game.obsMode==kitchen::ObsMode::only) {
            ShowWindow(pet,SW_HIDE);
        } else if (!IsWindowVisible(pet)) {
            render();
            ShowWindow(pet,SW_SHOWNOACTIVATE);
        }
        if (session.game.obsMode==kitchen::ObsMode::off) obsSurface.clear();
        controls.cancelInput();
        havePointer=false;
        dragging=false;
        if (!ready) MessageBoxW(pet,msg::obsStartFailed,appName,MB_OK|MB_ICONERROR);
    }

    void copyObsUrl() const {
        const auto url=session.obs.url();
        if (url.empty()) return;
        const std::wstring value(url.begin(),url.end());
        const auto size=(value.size()+1)*sizeof(wchar_t);
        auto data=GlobalAlloc(GMEM_MOVEABLE,size);
        if (!data) return;
        if (auto buffer=GlobalLock(data)) {
            std::memcpy(buffer,value.c_str(),size);
            GlobalUnlock(data);
            if (OpenClipboard(pet)) {
                if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT,data)) data=nullptr;
                CloseClipboard();
            }
        }
        if (data) GlobalFree(data);
    }

    void addObsMenu(HMENU root) const {
        const auto submenu=CreatePopupMenu();
        if (!submenu) return;
        for (int i=0;i<int(std::size(msg::obsModes));++i) {
            const bool unavailable=i==int(kitchen::ObsMode::only) && !trayReady;
            AppendMenuW(submenu,MF_STRING|(unavailable?MF_GRAYED:0),obsModeId+i,msg::obsModes[i].wide());
        }
        CheckMenuRadioItem(submenu,obsModeId,obsCopyId-1,obsModeId+int(session.game.obsMode),MF_BYCOMMAND);
        AppendMenuW(submenu,MF_SEPARATOR,0,nullptr);
        const auto url=session.obs.url();
        AppendMenuW(submenu,MF_STRING|(url.empty()?MF_GRAYED:0),obsCopyId,msg::obsCopyUrl.wide());
        if (!url.empty()) {
            const auto label=msg::obsUrlLabel.format(std::wstring(url.begin(),url.end()));
            AppendMenuW(submenu,MF_STRING|MF_GRAYED,0,label.c_str());
        }
        if (!AppendMenuW(root,MF_POPUP,reinterpret_cast<UINT_PTR>(submenu),msg::obsStream.wide()))
            DestroyMenu(submenu);
    }

    // Two menus, one set of command IDs: the pet window offers kitchen actions, the tray icon
    // offers session actions. Quit stays on both so pass-through can always be undone.
    void menu(bool fromTray) {
        HMENU root = CreatePopupMenu();
        HMENU sizes = fromTray ? nullptr : CreatePopupMenu();
        if (!root || (!fromTray && !sizes)) {
            if (root) DestroyMenu(root);
            if (sizes) DestroyMenu(sizes);
            return;
        }
        if (sizes)
            for (size_t i = 0; i < std::size(windowScales); ++i) {
                auto caption = msg::percent.format(windowScales[i]);
                AppendMenuW(sizes, MF_STRING | (session.game.scale == windowScales[i] ? MF_CHECKED : 0), scaleId + i, caption.c_str());
            }
        if (fromTray) {
            AppendMenuW(root, MF_STRING | (!rawReady ? MF_GRAYED : 0), pauseId,
                session.game.paused ? msg::resumeCooking.wide() : msg::pauseCooking.wide());
            AppendMenuW(root, MF_STRING | (passThrough ? MF_CHECKED : 0) | (!trayReady ? MF_GRAYED : 0),
                passthroughId, msg::letAllClicksPassThrough.wide());
            AppendMenuW(root, MF_STRING | (login_startup::enabled() ? MF_CHECKED : 0),
                        launchAtLoginId, msg::launchAtLogin.wide());
            AppendMenuW(root, MF_STRING, newGameId, msg::startOver.wide());
            AppendMenuW(root, MF_STRING, licenseId, msg::openSourceLicenses.wide());
        } else {
            AppendMenuW(root, MF_STRING, shopId, msg::kitchenTitle.wide());
            AppendMenuW(root, MF_STRING, trayLayoutId, msg::trayLayoutTitle.wide());
            AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(sizes), msg::scale.wide());
            sizes = nullptr;
            addObsMenu(root);
            AppendMenuW(root, MF_STRING, resetId, msg::moveToBottomRight.wide());
        }
        AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(root, MF_STRING, quitId, msg::quit.wide());
        POINT point{};
        GetCursorPos(&point);
        SetForegroundWindow(pet);
        menuOpen=true;
        UINT command = TrackPopupMenu(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, pet, nullptr);
        menuOpen=false;
        DestroyMenu(root);
        PostMessageW(pet, WM_NULL, 0, 0);
        if(command==shopId)openShop();
        else if(command==trayLayoutId){controls.kitchen.openTrayEditor(session.game);openShop();}
        else if (command == pauseId) {
            controls.togglePause(seconds());
            havePointer = false;
        } else if (command == licenseId) {
            struct alignas(DWORD) {DLGTEMPLATE dialog; WORD menu,windowClass,title;} layout{};
            layout.dialog.style=WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|DS_MODALFRAME|DS_CENTER;
            layout.dialog.cx=310;layout.dialog.cy=210;
            menuOpen=true;
            DialogBoxIndirectParamW(instance,&layout.dialog,pet,licenseDialog,reinterpret_cast<LPARAM>(font));
            menuOpen=false;
            havePointer=false;
        }
        else if (command == newGameId) performTool(kitchen::ToolAction::restart);
        else if (command == passthroughId) togglePassThrough();
        else if (command >= obsModeId && command < obsCopyId) setObsMode(kitchen::ObsMode(command-obsModeId));
        else if (command == obsCopyId) copyObsUrl();
        else if (command == launchAtLoginId) {
            if (!login_startup::setEnabled(!login_startup::enabled()))
                MessageBoxW(pet, msg::launchAtLoginFailed, appName, MB_OK | MB_ICONERROR);
        }
        else if (command == quitId) DestroyWindow(pet);
        else if (command == resetId || (command >= scaleId && command < scaleId + std::size(windowScales))) {
            if (command != resetId) {
                int difference = session.game.scale - windowScales[command - scaleId];
                session.setWindowPosition(session.game.x + surface.scene.width * difference / 100,
                                          session.game.y + surface.scene.height * difference / 100);
                session.setScale(windowScales[command - scaleId]);
            }
            place(command == resetId);
            session.game.save();
        }
    }

    void openTools(){
        if(!shop)return;
        controls.openPanel(seconds());havePointer=false;
        if(!toolsWindow){
            const float scale=kitchenScale;
            const DWORD style=WS_CAPTION|WS_SYSMENU;
            RECT bounds{0,0,LONG(std::lround(320*scale)),LONG(std::lround(158*scale))};
            const auto adjust=reinterpret_cast<BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT)>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"AdjustWindowRectExForDpi"));
            if(adjust)adjust(&bounds,style,FALSE,WS_EX_TOOLWINDOW,UINT(std::lround(96*scale)));
            else AdjustWindowRectEx(&bounds,style,FALSE,WS_EX_TOOLWINDOW);
            RECT owner{};GetWindowRect(shop,&owner);
            MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromWindow(shop,MONITOR_DEFAULTTONEAREST),&monitor);
            const int width=bounds.right-bounds.left,height=bounds.bottom-bounds.top;
            const int x=std::clamp(int((owner.left+owner.right-width)/2),int(monitor.rcWork.left),std::max(int(monitor.rcWork.left),int(monitor.rcWork.right-width)));
            const int y=std::clamp(int((owner.top+owner.bottom-height)/2),int(monitor.rcWork.top),std::max(int(monitor.rcWork.top),int(monitor.rcWork.bottom-height)));
            toolsWindow=CreateWindowExW(WS_EX_TOOLWINDOW,toolsClass,desktop::tools::title,style,x,y,width,height,shop,nullptr,instance,this);
            if(toolsWindow){
                toolsFont=CreateFontW(-int(std::lround(15*scale)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,ui_font::nativeName(msg::searchIngredients.wide()));
                auto control=[&](const wchar_t* type,const wchar_t* label,DWORD flags,int y,int height,UINT id){
                    return child(toolsWindow,type,label,flags,int(std::lround(18*scale)),int(std::lround(y*scale)),int(std::lround(284*scale)),int(std::lround(height*scale)),id,toolsFont);
                };
                control(L"STATIC",L"",SS_LEFT,17,32,toolsDescriptionId);
                control(L"BUTTON",desktop::tools::restart,BS_PUSHBUTTON|WS_TABSTOP,56,34,toolsRestartId);
                if constexpr(kitchen::debugTools)
                    control(L"BUTTON",desktop::tools::addCoins,BS_PUSHBUTTON|WS_TABSTOP,102,34,toolsCoinsId);
            }
        }
        if(toolsWindow){updateTools();ShowWindow(toolsWindow,SW_SHOWNORMAL);SetForegroundWindow(toolsWindow);
            SetFocus(GetDlgItem(toolsWindow,kitchen::debugTools?toolsCoinsId:toolsRestartId));
        }
    }

    void openShop(){
        controls.openPanel(seconds());havePointer=false;
        if(!shop){
            constexpr DWORD style=WS_CAPTION|WS_SYSMENU|WS_VSCROLL|WS_CLIPCHILDREN;
            const HMODULE user32=GetModuleHandleW(L"user32.dll");
            const auto getDpi=reinterpret_cast<UINT(WINAPI*)(HWND)>(GetProcAddress(user32,"GetDpiForWindow"));
            UINT dpi=96;if(pet && getDpi){const UINT actual=getDpi(pet);if(actual)dpi=actual;}
            kitchenScale=std::max(1.f,dpi/96.f);
            RECT bounds{0,0,LONG(std::lround(820*kitchenScale)),LONG(std::lround(650*kitchenScale))};
            const auto adjustDpi=reinterpret_cast<BOOL(WINAPI*)(LPRECT,DWORD,BOOL,DWORD,UINT)>(GetProcAddress(user32,"AdjustWindowRectExForDpi"));
            if(adjustDpi)adjustDpi(&bounds,style,FALSE,WS_EX_TOOLWINDOW,dpi);
            else AdjustWindowRectEx(&bounds,style,FALSE,WS_EX_TOOLWINDOW);
            MONITORINFO info{sizeof(info)};GetMonitorInfoW(MonitorFromWindow(pet,MONITOR_DEFAULTTONEAREST),&info);
            const int width=std::min(int(bounds.right-bounds.left),int(info.rcWork.right-info.rcWork.left)-16);
            const int height=std::min(int(bounds.bottom-bounds.top),int(info.rcWork.bottom-info.rcWork.top)-16);
            int x=session.game.x+int((surface.scene.offsetX+art::faceX)*session.game.scale/100.f)-width/2;
            int y=session.game.y-height+48;
            x=std::clamp(x,int(info.rcWork.left),std::max(int(info.rcWork.left),int(info.rcWork.right)-width));
            y=std::clamp(y,int(info.rcWork.top),std::max(int(info.rcWork.top),int(info.rcWork.bottom)-height));
            shop=CreateWindowExW(WS_EX_TOOLWINDOW,shopClass,msg::kitchenWindowTitle.wide(),style,
                                 x,y,width,height,pet,nullptr,instance,this);
        }
        if(shop){kitchenScroll.jump(controls.kitchen.scroll);updateShop();ShowWindow(shop,SW_SHOWNORMAL);SetForegroundWindow(shop);SetFocus(shop);}
    }

    HWND child(HWND parent, const wchar_t* type, const wchar_t* title, DWORD style, int x, int y,
        int width, int height, UINT id = 0, HFONT custom = nullptr) {
        HWND handle = CreateWindowExW(0, type, title, WS_CHILD | WS_VISIBLE | style, x, y, width, height,
            parent, reinterpret_cast<HMENU>(static_cast<UINT_PTR>(id)), instance, nullptr);
        SendMessageW(handle, WM_SETFONT, reinterpret_cast<WPARAM>(custom ? custom : font), TRUE);
        return handle;
    }
};

App* context(HWND window, UINT msg, LPARAM data) {
    if (msg == WM_NCCREATE) {
        auto* creation = reinterpret_cast<CREATESTRUCTW*>(data);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
    }
    return reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
}

LRESULT CALLBACK ingredientSearchProc(HWND window,UINT msg,WPARAM param,LPARAM data){
    auto* app=reinterpret_cast<App*>(GetWindowLongPtrW(window,GWLP_USERDATA));
    if(!app || !app->originalSearchProc)return DefWindowProcW(window,msg,param,data);
    if(msg==WM_KEYDOWN){
        if(param==VK_ESCAPE){if(!app->controls.kitchen.foodSearch.empty())SetWindowTextW(window,L"");else SetFocus(app->shop);return 0;}
        if(param==VK_RETURN || param==VK_TAB){SetFocus(app->shop);return 0;}
    }
    if(msg==WM_CHAR && (param==VK_RETURN || param==VK_ESCAPE || param==VK_TAB))return 0;
    if(msg==WM_MOUSEWHEEL)return SendMessageW(app->shop,msg,param,data);
    return CallWindowProcW(app->originalSearchProc,window,msg,param,data);
}

LRESULT CALLBACK shopProc(HWND window,UINT msg,WPARAM param,LPARAM data){
    App* app=context(window,msg,data);
    if(!app)return DefWindowProcW(window,msg,param,data);
    switch(msg){
    case WM_CREATE:app->shop=window;return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PRINTCLIENT:app->drawShop(reinterpret_cast<HDC>(param));return 0;
    case WM_PAINT:{PAINTSTRUCT paint{};HDC dc=BeginPaint(window,&paint);app->drawShop(dc);EndPaint(window,&paint);return 0;}
    case WM_SIZE:app->updateShop();return 0;
    case WM_COMMAND:
        if(LOWORD(param)==ingredientSearchId && HIWORD(param)==EN_CHANGE && reinterpret_cast<HWND>(data)==app->ingredientSearch){
            wchar_t query[81]{};GetWindowTextW(app->ingredientSearch,query,81);
            if(app->controls.kitchen.search(query)){app->stopKitchenScroll();app->kitchenScroll.jump(0);app->updateShop();}
            return 0;
        }
        break;
    case WM_CTLCOLOREDIT:
        if(reinterpret_cast<HWND>(data)==app->ingredientSearch){SetTextColor(reinterpret_cast<HDC>(param),RGB(81,68,58));SetBkColor(reinterpret_cast<HDC>(param),RGB(255,252,242));return reinterpret_cast<LRESULT>(app->searchBrush);}break;
    case WM_LBUTTONDOWN:{
        app->stopKitchenScroll();SetFocus(window);
        const auto client=app->kitchenClient();
        if(app->controls.kitchen.pointerDown(app->session.game,short(LOWORD(data))/app->kitchenScale,
                                            short(HIWORD(data))/app->kitchenScale,client.cx,client.cy,seconds())){
            SetCapture(window);app->updateShop();
        }
        return 0;
    }
    case WM_LBUTTONDBLCLK:
        app->stopKitchenScroll();
        if(backkitchen::onToolsTitle(short(LOWORD(data))/app->kitchenScale,short(HIWORD(data))/app->kitchenScale))
            app->openTools();
        return 0;
    case WM_LBUTTONUP:{
        const auto client=app->kitchenClient();
        app->stopKitchenScroll();
        float y=short(HIWORD(data))/app->kitchenScale;
        if(y>=app->controls.kitchen.top(app->session.game) && y<client.cy-48)
            y+=float(app->kitchenScroll.position-app->controls.kitchen.scroll);
        const bool changed=app->controls.pointerUp(short(LOWORD(data))/app->kitchenScale,y,client.cx,client.cy,seconds());
        if(GetCapture()==window)ReleaseCapture();
        app->kitchenChanged(changed);return 0;
    }
    case WM_RBUTTONUP:{
        const auto client=app->kitchenClient();
        if(app->controls.kitchen.trayRightClick(app->session.game,short(LOWORD(data))/app->kitchenScale,
                                                short(HIWORD(data))/app->kitchenScale,client.cx,client.cy))app->updateShop();
        return 0;
    }
    case WM_MOUSEMOVE:{
        const auto client=app->kitchenClient();
        auto& ui=app->controls.kitchen;
        const int dragged=ui.dragTray;
        if(ui.pointerMove(app->session.game,short(LOWORD(data))/app->kitchenScale,
                           short(HIWORD(data))/app->kitchenScale,client.cx,client.cy,seconds())){
            if(dragged>=0 && ui.dragTray==dragged)app->invalidateTrayOverlay();
            else app->updateShop();
        }
        return 0;
    }
    case WM_CAPTURECHANGED:app->controls.kitchen.cancelPointer();app->updateShop();return 0;
    case WM_MOUSEWHEEL:{
        app->controls.kitchen.suppressTrayPress();
        if(app->controls.flipAlbumPage(-short(HIWORD(param)))){app->kitchenChanged(true);return 0;}
        app->queueKitchenScroll(-double(short(HIWORD(param)))*54/WHEEL_DELTA);return 0;
    }
    case WM_VSCROLL:{
        app->controls.kitchen.suppressTrayPress();
        const auto client=app->kitchenClient();int change=0;bool direct=false;
        int target=app->controls.kitchen.scroll;
        switch(LOWORD(param)){
        case SB_LINEUP:change=-42;break;case SB_LINEDOWN:change=42;break;
        case SB_PAGEUP:change=-int(client.cy-210);break;case SB_PAGEDOWN:change=int(client.cy-210);break;
        case SB_TOP:target=0;direct=true;break;
        case SB_BOTTOM:target=app->controls.kitchen.maximum(app->session.game,client.cy);direct=true;break;
        case SB_THUMBPOSITION:case SB_THUMBTRACK:{
            SCROLLINFO info{sizeof(info),SIF_TRACKPOS};GetScrollInfo(window,SB_VERT,&info);target=info.nTrackPos;direct=true;break;}
        }
        if(direct)app->jumpKitchenScroll(target);else if(change)app->queueKitchenScroll(change);
        return 0;
    }
    case WM_KEYDOWN:case WM_SYSKEYDOWN:{
        const auto key=App::windowKey(param,data);
        if(app->controls.kitchen.capturingKey) {
            if(!(data&(LPARAM(1)<<30)))app->controls.capture(key);
            app->updateShop();return 0;
        }
        if(app->controls.captured || (app->controls.isTossKey(key) && app->controls.acceptsToss(desktop::Focus::kitchen)))return 0;
        if(param==VK_ESCAPE){
            if(app->controls.kitchen.exitTrayMode(app->session.game))app->updateShop();
            else DestroyWindow(window);
            return 0;
        }
        const auto client=app->kitchenClient();
        if(param==VK_PRIOR || param==VK_NEXT){app->queueKitchenScroll(param==VK_NEXT?int(client.cy-210):-int(client.cy-210));return 0;}
        app->stopKitchenScroll();
        const bool changed=app->controls.navigate(key,client.cy);
        app->kitchenChanged(changed);return 0;
    }
    case WM_KEYUP:case WM_SYSKEYUP:
        if(app->controls.releaseCapture(App::windowKey(param,data)))return 0;
        break;
    case WM_KILLFOCUS:
        app->controls.cancelInput();app->updateShop();return 0;
    case WM_TIMER:
        if(param==kitchenScrollTimer){app->advanceKitchenScroll(seconds());return 0;}
        break;
    case WM_DESTROY:app->releaseIngredientSearch();app->controls.cancelInput();app->controls.kitchen.exitTrayMode(app->session.game);app->stopKitchenScroll();app->kitchenCache.clear();app->shop=nullptr;return 0;
    }
    return DefWindowProcW(window,msg,param,data);
}

LRESULT CALLBACK toolsProc(HWND window,UINT msg,WPARAM param,LPARAM data){
    App* app=context(window,msg,data);
    if(!app)return DefWindowProcW(window,msg,param,data);
    switch(msg){
    case WM_CREATE:app->toolsWindow=window;return 0;
    case WM_ACTIVATE:if(LOWORD(param)!=WA_INACTIVE)app->updateTools();return 0;
    case WM_COMMAND:
        if(HIWORD(param)!=BN_CLICKED)break;
        if(LOWORD(param)==toolsRestartId){app->performTool(kitchen::ToolAction::restart);return 0;}
        if constexpr(kitchen::debugTools) {
            if(LOWORD(param)==toolsCoinsId){app->performTool(kitchen::ToolAction::addCoins);return 0;}
        }
        break;
    case WM_KEYDOWN:if(param==VK_ESCAPE){DestroyWindow(window);return 0;}break;
    case WM_DESTROY:
        app->toolsWindow=nullptr;if(app->toolsFont){DeleteObject(app->toolsFont);app->toolsFont=nullptr;}
        return 0;
    }
    return DefWindowProcW(window,msg,param,data);
}

LRESULT CALLBACK petProc(HWND window, UINT msg, WPARAM param, LPARAM data) {
    App* app = context(window, msg, data);
    if (!app) return DefWindowProcW(window, msg, param, data);
    if (msg == app->taskbarCreated) {
        app->addTray();
        if (!app->trayReady && app->session.game.obsMode==kitchen::ObsMode::only)
            app->setObsMode(kitchen::ObsMode::both);
        return 0;
    }
    switch (msg) {
    case WM_COMMAND:
        if(LOWORD(param)==shopId){app->openShop();return 0;}
        break;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_INPUT:
        app->onRaw(reinterpret_cast<HRAWINPUT>(data));
        break;
    case WM_INPUT_DEVICE_CHANGE:
        if (param == GIDC_REMOVAL) {
            const auto device=static_cast<std::uintptr_t>(data);app->mouseHeld.erase(device);
            app->controls.removeDevice(device);
            for (auto it = app->pressed.begin(); it != app->pressed.end();) {
                if (std::get<0>(*it) == static_cast<std::uintptr_t>(data)) it = app->pressed.erase(it);
                else ++it;
            }
        }
        return 0;
    case WM_RBUTTONUP:
        app->menu(false);
        return 0;
    case trayMessage:
        if (data == WM_RBUTTONUP || data == WM_LBUTTONUP) app->menu(true);
        return 0;
    case WM_LBUTTONDOWN:{
        int id=app->surface.viewport().ingredientAt(app->session.game,short(LOWORD(data)),short(HIWORD(data)));
        if(id>=0){app->prefer(id);return 0;}
        app->dragging = true;
        GetCursorPos(&app->dragStart);
        app->windowStart = {app->session.game.x, app->session.game.y};
        return 0;
    }
    case WM_LBUTTONUP:
        if (app->dragging) {
            app->moveDrag();
            app->finishDrag();
        }
        return 0;
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        app->place();
        return 0;
    case WM_QUERYENDSESSION:
        app->session.game.save();
        return TRUE;
    case WM_TIMER:
        app->tick(seconds());
        return 0;
    case WM_DESTROY:
        KillTimer(window, 1);
        if (app->trayReady) Shell_NotifyIconW(NIM_DELETE, &app->tray);
        if (!app->session.game.save())
            MessageBoxW(nullptr, msg::saveFailedOnQuit.wide(), appName, MB_OK | MB_ICONWARNING);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, param, data);
}

int run(HINSTANCE instance) {
    using SetDpiContext=BOOL(WINAPI*)(HANDLE);
    const auto setDpiContext=reinterpret_cast<SetDpiContext>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDpiAwarenessContext"));
    if (!setDpiContext || !setDpiContext(reinterpret_cast<HANDLE>(INT_PTR(-4))))
        SetProcessDPIAware();
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type);
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.hIcon = appIcon(instance,SM_CXICON,SM_CYICON);
    type.hIconSm = appIcon(instance,SM_CXSMICON,SM_CYSMICON);
    type.lpfnWndProc = petProc;
    type.lpszClassName = petClass;
    if (!RegisterClassExW(&type)) return 1;
    type.lpfnWndProc = shopProc;
    type.lpszClassName = shopClass;
    type.style=CS_DBLCLKS;
    if (!RegisterClassExW(&type)) return 1;
    type.lpfnWndProc=toolsProc;type.lpszClassName=toolsClass;type.style=0;
    type.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassExW(&type))return 1;

    player_files::Profile profile(saveLocation());
    App app(instance,profile.save);
    app.pet = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        petClass, appName, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, &app);
    if (!app.pet) return 1;

    app.session.motion.activity = seconds();
    app.place();
    app.addTray();
    app.setObsMode(app.session.game.obsMode);
    RAWINPUTDEVICE input[]={{0x01,0x06,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,app.pet},{0x01,0x02,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,app.pet}};
    app.rawReady=RegisterRawInputDevices(input,2,sizeof(RAWINPUTDEVICE))!=FALSE;
    if(!app.rawReady)app.rawReady=RegisterRawInputDevices(input,1,sizeof(RAWINPUTDEVICE))!=FALSE;
    if (!app.rawReady)
        MessageBoxW(nullptr, msg::keyboardInputUnavailable.wide(), appName, MB_OK | MB_ICONWARNING);

    SetTimer(app.pet, 1, 16, nullptr);
    MSG message{};
    BOOL result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return result == -1 ? 1 : int(message.wParam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    ULONG count=0, size=0;
    std::vector<std::string> languages;
    if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME,&count,nullptr,&size) && size) {
        std::vector<wchar_t> buffer(size);
        if (GetUserPreferredUILanguages(MUI_LANGUAGE_NAME,&count,buffer.data(),&size)) {
            for (auto* p=buffer.data(); *p; p+=std::wcslen(p)+1)
                languages.emplace_back(p,p+std::wcslen(p));
        }
    }
    if (languages.empty()) {
        wchar_t tag[LOCALE_NAME_MAX_LENGTH]{};
        if (LCIDToLocaleName(MAKELCID(GetUserDefaultUILanguage(),SORT_DEFAULT),tag,LOCALE_NAME_MAX_LENGTH,0))
            languages.emplace_back(tag,tag+std::wcslen(tag));
    }
    i18n::selectLanguages(languages);
    ULONG_PTR graphics = 0;
    Gdiplus::GdiplusStartupInput settings;
    if (Gdiplus::GdiplusStartup(&graphics, &settings, nullptr) != Gdiplus::Ok) {
        return 1;
    }
    int status = 1;
    try {
        const ui_font::EmbeddedSet fonts;
        status = run(instance);
    } catch (const player_files::InUse&) {
        MessageBoxW(nullptr,msg::saveAlreadyOpen.wide(),appName,MB_OK|MB_ICONINFORMATION);
        status=0;
    } catch (const std::exception &error) {
        // The dialog used to hide what actually failed, which made a missing save field look
        // like a permissions problem. Show the reason underneath the general hint.
        std::wstring text = msg::gameDataPermissionError.wide();
        if (const int size = MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, nullptr, 0); size > 1) {
            std::wstring detail(size - 1, 0);
            MultiByteToWideChar(CP_UTF8, 0, error.what(), -1, detail.data(), size);
            text += L"\n\n" + detail;
        }
        MessageBoxW(nullptr,text.c_str(),appName,MB_OK|MB_ICONERROR);
    }
    Gdiplus::GdiplusShutdown(graphics);
    return status;
}
