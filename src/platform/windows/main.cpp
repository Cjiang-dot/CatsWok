#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <chrono>
#include <set>
#include <map>
#include <tuple>
#include "core/session.h"
#include "core/save_location.h"
#include "scene/art.h"
#include "kitchen_render.h"

#ifndef CATKITCHEN_ENABLE_GM
#define CATKITCHEN_ENABLE_GM 1
#endif

namespace {
constexpr wchar_t appName[] = L"猫猫炒炒炒";
constexpr wchar_t petClass[] = L"CatsWok.Pet";
constexpr wchar_t shopClass[] = L"CatsWok.Shop";
#if CATKITCHEN_ENABLE_GM
constexpr wchar_t gmClass[] = L"CatsWok.GM";
#else
constexpr wchar_t restartClass[] = L"CatsWok.Restart";
constexpr UINT restartId=504;
#endif
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT shopId = 201, pauseId = 202, passthroughId = 203, resetId = 204, quitId = 205;
constexpr UINT licenseId = 206, scaleId = 400;
#if CATKITCHEN_ENABLE_GM
constexpr UINT gmResetId=501,gmAddCoinsId=502,gmBalanceId=503;
#endif
constexpr UINT_PTR kitchenScrollTimer=2;
constexpr UINT ingredientSearchId=601;
LRESULT CALLBACK ingredientSearchProc(HWND,UINT,WPARAM,LPARAM);
constexpr int scales[] = {65, 80, 100, 120, 140};

using Clock = std::chrono::steady_clock;
const auto started = Clock::now();

double seconds() {
    return std::chrono::duration<double>(Clock::now() - started).count();
}

std::filesystem::path savePath() {
    if (const auto* dir = _wgetenv(L"CATSWOK_DATA_DIR"); dir && *dir) return playerSaveFile({}, dir);
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &folder)))
        throw std::runtime_error("Local application data directory unavailable");
    std::filesystem::path root(folder);
    CoTaskMemFree(folder);
    return playerSaveFile(root);
}

struct Surface {
    art::SceneLayout scene;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = nullptr;
    HGDIOBJ previous = nullptr;
    void* pixels = nullptr;
    SIZE size{};
    art::NoodleVisuals noodles;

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
        if (!dc) return false;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!bitmap) return false;
        previous = SelectObject(dc, bitmap);
        size = {width, height};
        return true;
    }

    int ingredientAt(const Game& game,int x,int y) const {
        if(x<0 || y<0 || x>=size.cx || y>=size.cy)return -1;
        return art::hitTray(game,float(x)*scene.width/size.cx-scene.offsetX,float(y)*scene.height/size.cy);
    }

    void ingredientLabel(Gdiplus::Graphics& g,int id,const Game& game) const {
        using namespace Gdiplus;
        g.ResetTransform();
        const auto tray=art::TrayLayout(game.equipped).trays[id];
        float sx=float(size.cx)/scene.width,sy=float(size.cy)/scene.height;
        float cx=(scene.offsetX+art::faceX+(tray.center.x-art::faceX)*.92f)*sx;
        float top=(240+(tray.center.y-15*tray.scale-218)*.92f)*sy;
        FontFamily family(ui_font::name());
        Font font(&family,std::max(14.f,15.f*sy),ui_font::style(true),UnitPixel);
        RectF text;
        std::wstring labelText=catalog[id].name;
        if(game.biasedIngredient(id))labelText+=L" · "+std::to_wstring(game.biasChance)+(game.preferredSlot>=0 || game.focusedRegion>=0?L"%偏向组":L"%偏向");
        g.MeasureString(labelText.c_str(),-1,&font,PointF(0,0),&text);
        float w=std::ceil(text.Width)+12,h=std::ceil(text.Height)+4;
        float x=std::clamp(cx-w/2,2.f,float(size.cx)-w-2);
        float y=std::max(2.f,top-h-4);
        art::roundBox(g,0x433B34,x,y,w,h,7);
        SolidBrush label(art::rgb(0xFFF8E9));
        g.DrawString(labelText.c_str(),-1,&font,PointF(x+6,y+2),&label);
    }
    void draw(const Game& game, const art::Motion& motion,int hovered=-1) {
        Gdiplus::Bitmap image(size.cx, size.cy, size.cx * 4, PixelFormat32bppPARGB,
            static_cast<BYTE*>(pixels));
        Gdiplus::Graphics graphics(&image);
        graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
        graphics.ScaleTransform(float(size.cx)/scene.width,float(size.cy)/scene.height);
        graphics.TranslateTransform(float(scene.offsetX),0);
        art::draw(graphics, game, motion,&noodles);
        if(game.displayed(hovered))ingredientLabel(graphics,hovered,game);
        graphics.Flush(Gdiplus::FlushIntentionSync);
    }
};

struct App {
    explicit App(HINSTANCE instance, std::filesystem::path path = savePath())
        : instance(instance), session(std::move(path)) {
        session.startClock(seconds());
        font = CreateFontW(-17, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_font::name());
        titleFont = CreateFontW(-26, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, ui_font::name());
    }

    ~App() {
        stopKitchenScroll();
        if (font) DeleteObject(font);
        if (titleFont) DeleteObject(titleFont);
        if (gmFont) DeleteObject(gmFont);
        if (searchFont) DeleteObject(searchFont);
        if (searchBrush) DeleteObject(searchBrush);
        if (shopBrush) DeleteObject(shopBrush);
    }

    HINSTANCE instance;
    kitchen::Session session;
    Surface surface;
    HWND pet = nullptr, shop = nullptr, gm = nullptr;
    HWND ingredientSearch=nullptr;
    WNDPROC originalSearchProc=nullptr;
    HFONT searchFont=nullptr;
    float searchFontScale=0;
    HBRUSH searchBrush=CreateSolidBrush(RGB(255,252,242));
    backkitchen::UI kitchenUI;
    backkitchen::PageCache kitchenCache;
    backkitchen::ScrollAnimation kitchenScroll;
    backkitchen::AnimationClock kitchenClock;
    bool kitchenScrolling=false;
    double kitchenScrollTime=0;
    float kitchenScale=1;
    HFONT font = nullptr, titleFont = nullptr, gmFont = nullptr;
    HBRUSH shopBrush = CreateSolidBrush(RGB(255, 245, 226));
    NOTIFYICONDATAW tray{};
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    bool passThrough = false, trayReady = false, rawReady = false,menuOpen=false;
    bool dragging = false;
    POINT dragStart{}, windowStart{};
    POINT pointer{};
    bool havePointer = false;
    std::set<std::tuple<std::uintptr_t, USHORT, USHORT>> pressed;
    decltype(pressed) tossHeld;
    std::map<std::uintptr_t,unsigned> mouseHeld;
    bool captureBlock=false;
    TossKey blockedKey;
    bool recordKey(WPARAM key,LPARAM data){
        if(!kitchenUI.capturingKey)return false;
        if(data&(LPARAM(1)<<30))return true;
        unsigned scan=unsigned((data>>16)&255),flags=(data&(LPARAM(1)<<24))?RI_KEY_E0:0;
        unsigned vk=unsigned(key);if(vk==VK_PROCESSKEY && scan)vk=MapVirtualKeyW(scan|((flags&RI_KEY_E0)?0xE000:0),MAPVK_VSC_TO_VK_EX);
        if(vk==0 || vk>=255 || vk==VK_PROCESSKEY || vk==VK_PACKET){kitchenUI.note=L"请按一个普通键、方向键或功能键。";updateShop();return true;}
        if(vk==VK_PAUSE){scan=0;flags=RI_KEY_E1;}
        blockedKey={vk,scan,flags};captureBlock=true;kitchenUI.capturingKey=false;
        if(vk==VK_ESCAPE)kitchenUI.note=L"已取消改键，保留原按键。";
        else{session.game.controls.key=blockedKey;session.game.dirty=true;kitchenUI.note=L"颠锅按键已设为："+keycode::label(session.game.controls.key);}
        tossHeld.clear();kitchenChanged(vk!=VK_ESCAPE);return true;
    }

    bool kitchenHasInput() const{
        if(menuOpen)return true;
        if(!shop && !gm)return false;
        for(HWND window=GetForegroundWindow();window;window=GetWindow(window,GW_OWNER))
            if((shop && window==shop) || (gm && window==gm))return true;
        return false;
    }
    bool keyTossBlocked() const {
        if(menuOpen || dragging || kitchenUI.capturingKey || captureBlock)return true;
        if(!kitchenHasInput())return false;
        // The settings page is also a live control test area; GM and other pages stay isolated.
        return !(session.game.kitchenTab==5 && GetForegroundWindow()==shop);
    }
    bool mouseMotionBlocked(POINT point) const {
        if(menuOpen || dragging || kitchenUI.capturingKey)return true;
        if(kitchenHasInput() && GetForegroundWindow()!=shop)return true;
        HWND over=WindowFromPoint(point),root=over?GetAncestor(over,GA_ROOT):nullptr;
        return (shop && (over==shop || root==shop)) || (gm && (over==gm || root==gm));
    }
    void updateGm(){
#if CATKITCHEN_ENABLE_GM
        if(gm)SetWindowTextW(GetDlgItem(gm,gmBalanceId),(L"当前金币："+std::to_wstring(session.game.coins)).c_str());
#endif
    }
#if CATKITCHEN_ENABLE_GM
    bool addGmCoins(){
        const auto before=session.game.coins;
        session.game.coins=std::min(session.game.coins,std::numeric_limits<std::int64_t>::max()-1000)+1000;session.game.dirty=true;
        if(!session.game.save()){session.game.coins=before;session.game.dirty=true;return false;}
        updateShop();updateGm();return true;
    }
#endif
    bool restartGame(){
        if (!session.restart(seconds())) return false;
        surface.noodles = {};
        pressed.clear();tossHeld.clear();mouseHeld.clear();captureBlock=false;havePointer=false;dragging=false;
        stopKitchenScroll();kitchenUI={};kitchenScroll.jump(0);
        if(passThrough)togglePassThrough();
        place(true);session.game.dirty=true;const bool saved=session.game.save();updateShop();updateGm();return saved;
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
            SendMessageW(ingredientSearch,0x1501,TRUE,reinterpret_cast<LPARAM>(L"输入食材名称")); // EM_SETCUEBANNER, supported since Vista.
        }
        if(searchFontScale!=kitchenScale){
            auto next=CreateFontW(-int(std::lround(14*kitchenScale)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,ui_font::name());
            if(next){SendMessageW(ingredientSearch,WM_SETFONT,reinterpret_cast<WPARAM>(next),TRUE);if(searchFont)DeleteObject(searchFont);searchFont=next;searchFontScale=kitchenScale;}
        }
        wchar_t current[81]{};GetWindowTextW(ingredientSearch,current,81);
        if(kitchenUI.foodSearch!=current)SetWindowTextW(ingredientSearch,kitchenUI.foodSearch.c_str());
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
        const auto client=kitchenClient();kitchenUI.constrain(session.game,client.cy);
        kitchenScroll.constrain(kitchenUI.maximum(session.game,client.cy));
        if(!kitchenScrolling && std::lround(kitchenScroll.position)!=kitchenUI.scroll)kitchenScroll.jump(kitchenUI.scroll);
        const int page=std::max(1,int(client.cy-48-kitchenUI.top(session.game)));
        SCROLLINFO info{sizeof(info),SIF_RANGE|SIF_PAGE|SIF_POS};
        info.nMin=0;info.nMax=kitchenUI.maximum(session.game,client.cy)+page-1;
        info.nPage=UINT(page);info.nPos=kitchenUI.scroll;SetScrollInfo(shop,SB_VERT,&info,TRUE);
        InvalidateRect(shop,nullptr,FALSE);
    }
    void drawShop(HDC dc){
        RECT r{};GetClientRect(shop,&r);
        if(r.right<=0 || r.bottom<=0)return;
        if(kitchenCache.draw(dc,kitchenUI,session.game,r.right,r.bottom,kitchenScale,kitchenScroll.position))return;
        Gdiplus::Bitmap image(r.right,r.bottom,PixelFormat32bppPARGB);
        const auto client=kitchenClient();
        {Gdiplus::Graphics graph(&image);graph.ScaleTransform(kitchenScale,kitchenScale);kitchenUI.paint(graph,session.game,client.cx,client.cy);}
        Gdiplus::Graphics graph(dc);graph.SetPageUnit(Gdiplus::UnitPixel);graph.DrawImage(&image,0,0,r.right,r.bottom);
    }
    void stopKitchenScroll(){
        if(shop)KillTimer(shop,kitchenScrollTimer);
        kitchenClock.end();kitchenScrolling=false;
        kitchenScroll.target=kitchenScroll.position;
    }
    void jumpKitchenScroll(double value){
        stopKitchenScroll();
        const auto client=kitchenClient();
        kitchenScroll.jump(std::clamp(value,0.0,double(kitchenUI.maximum(session.game,client.cy))));
        kitchenUI.scroll=int(std::lround(kitchenScroll.position));
        updateShop();if(shop)UpdateWindow(shop);
    }
    void queueKitchenScroll(double amount){
        if(!shop)return;
        const auto client=kitchenClient();
        if(!kitchenScrolling && std::lround(kitchenScroll.position)!=kitchenUI.scroll)kitchenScroll.jump(kitchenUI.scroll);
        const int limit=kitchenUI.maximum(session.game,client.cy);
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
        const auto client=kitchenClient();kitchenScroll.constrain(kitchenUI.maximum(session.game,client.cy));
        const bool moved=kitchenScroll.step(now-kitchenScrollTime);kitchenScrollTime=now;
        kitchenUI.scroll=int(std::lround(kitchenScroll.position));
        SCROLLINFO info{sizeof(info),SIF_POS};info.nPos=kitchenUI.scroll;SetScrollInfo(shop,SB_VERT,&info,TRUE);
        if(moved){
            RECT area{};GetClientRect(shop,&area);
            area.top=LONG(std::lround((kitchenUI.top(session.game)-1)*kitchenScale));
            area.bottom=LONG(std::lround((client.cy-48)*kitchenScale));
            InvalidateRect(shop,&area,FALSE);UpdateWindow(shop);
        }
        if(!kitchenScroll.active())stopKitchenScroll();
    }
    void kitchenChanged(bool changed=true){
        stopKitchenScroll();kitchenScroll.jump(kitchenUI.scroll);
        if(!session.game.controls.usesKeyboard() || kitchenUI.capturingKey)tossHeld.clear();
        session.syncEquipment();
        if(changed){if(session.game.dirty)session.game.save();place();}
        updateShop();
    }

    void prefer(int id){
        if(session.game.prefer(id)){session.game.save();updateShop();render();}
    }
    void tick(double now) {
        if (dragging) {
            if (GetAsyncKeyState(VK_LBUTTON) & 0x8000) moveDrag();
            else finishDrag();
        }
        kitchen::FrameInput input;
        POINT current{};
        const bool sampled = GetCursorPos(&current) != FALSE;
        if (sampled) {
            const float scale = session.game.scale / 100.f;
            input.gazeFromEyes = kitchen::Vec{(current.x-session.game.x)/scale-surface.scene.offsetX-art::faceX,
                                               (current.y-session.game.y)/scale-art::eyeY};
            if (havePointer && !dragging && !mouseMotionBlocked(current))
                input.pointerDelta = {float(current.x-pointer.x),float(current.y-pointer.y)};
        }
        input.tossKeyHeld = !tossHeld.empty() && !keyTossBlocked();
        if (session.step(now, input)) {
            updateShop();
#if CATKITCHEN_ENABLE_GM
            updateGm();
#endif
        }
        pointer = current;
        havePointer = sampled;
        render();
    }

    void syncScene(){
        const double receiptAge=session.motion.now-session.motion.lastBox;
        const auto next=art::sceneLayout(session.game,receiptAge>=0 && receiptAge<6);
        if(surface.bitmap && next.offsetX!=surface.scene.offsetX && session.game.x!=INT_MIN){
            session.game.x+=int(std::lround((surface.scene.offsetX-next.offsetX)*session.game.scale/100.f));session.game.dirty=true;
        }
        surface.scene=next;
    }
    void render() {
        syncScene();
        int width=surface.scene.width*session.game.scale/100;
        int height=surface.scene.height*session.game.scale/100;
        if (!surface.resize(width, height)) return;
        int hovered=-1;
        if(havePointer && !dragging && !passThrough){
            hovered=surface.ingredientAt(session.game,pointer.x-session.game.x,pointer.y-session.game.y);
            if(hovered>=0 && WindowFromPoint(pointer)!=pet)hovered=-1;
        }
        surface.draw(session.game, session.motion,hovered);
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
            session.game.x = work.right - width - 14;
            session.game.y = work.bottom - height + 2;
        } else {
            POINT middle{session.game.x + width / 2, session.game.y + height / 2};
            MONITORINFO monitor{sizeof(monitor)};
            if (GetMonitorInfoW(MonitorFromPoint(middle, MONITOR_DEFAULTTONEAREST), &monitor)) {
                work = monitor.rcWork;
                session.game.x = std::clamp(session.game.x, int(work.left), std::max(int(work.left), int(work.right) - width));
                session.game.y = std::clamp(session.game.y, int(work.top), std::max(int(work.top), int(work.bottom) - height));
            }
        }
        render();
    }

    void moveDrag() {
        POINT point{};
        GetCursorPos(&point);
        session.game.x = windowStart.x + point.x - dragStart.x;
        session.game.y = windowStart.y + point.y - dragStart.y;
    }

    void finishDrag() {
        dragging = false;
        place();
        session.game.dirty = true;
        session.game.save();
    }

    void onKey() {
        if(session.game.paused || kitchenHasInput())return;
        const double now = seconds();
        if(!havePointer)havePointer=GetCursorPos(&pointer)!=FALSE;
        session.season(now);
    }

    void onKeyboard(const RAWINPUT& input) {
        const auto& key = input.data.keyboard;
        if (key.VKey == 0 || key.VKey >= 255 || key.MakeCode == KEYBOARD_OVERRUN_MAKE_CODE) return;
        auto id = std::make_tuple(reinterpret_cast<std::uintptr_t>(input.header.hDevice), key.MakeCode,
            static_cast<USHORT>((key.Flags & (RI_KEY_E0 | RI_KEY_E1)) | (key.MakeCode ? 0 : key.VKey << 3)));
        if(key.Flags&RI_KEY_BREAK){
            pressed.erase(id);tossHeld.erase(id);
            if(captureBlock && blockedKey.matches(key.VKey,key.MakeCode,key.Flags))captureBlock=false;
            return;
        }
        if(!pressed.insert(id).second)return;
        if(kitchenUI.capturingKey || captureBlock)return;
        if(session.game.controls.usesKeyboard() && session.game.controls.key.matches(key.VKey,key.MakeCode,key.Flags)){
            if(session.game.paused || keyTossBlocked())return;
            tossHeld.insert(id); session.pressToss(seconds()); return;
        }
        onKey();
    }
    void mouseButtons(std::uintptr_t device,USHORT flags,bool blocked){
        auto& held=mouseHeld[device];
        const USHORT down[]={RI_MOUSE_LEFT_BUTTON_DOWN,RI_MOUSE_RIGHT_BUTTON_DOWN,RI_MOUSE_MIDDLE_BUTTON_DOWN};
        const USHORT up[]={RI_MOUSE_LEFT_BUTTON_UP,RI_MOUSE_RIGHT_BUTTON_UP,RI_MOUSE_MIDDLE_BUTTON_UP};
        for(unsigned n=0;n<3;++n){const unsigned bit=1u<<n;
            if(flags&down[n]){const bool fresh=(held&bit)==0;held|=bit;if(fresh && !blocked && (session.game.controls.mouseAdd&bit))onKey();}
            if(flags&up[n])held&=~bit;
        }
        if(!held)mouseHeld.erase(device);
    }
    void onMouse(const RAWINPUT& input){
        const USHORT flags=input.data.mouse.usButtonFlags;if(!(flags&0x3f))return;
        bool blocked=session.game.paused || kitchenHasInput() || kitchenUI.capturingKey || dragging;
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
        tray.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        lstrcpynW(tray.szTip, appName, int(std::size(tray.szTip)));
        trayReady = Shell_NotifyIconW(NIM_ADD, &tray) != FALSE;
        if (!trayReady && passThrough) togglePassThrough();
    }

    void togglePassThrough() {
        passThrough = !passThrough && trayReady;
        LONG_PTR style = GetWindowLongPtrW(pet, GWL_EXSTYLE);
        SetWindowLongPtrW(pet, GWL_EXSTYLE, passThrough ? style | WS_EX_TRANSPARENT : style & ~WS_EX_TRANSPARENT);
    }

    void menu() {
        HMENU root = CreatePopupMenu(), sizes = CreatePopupMenu();
        if (!root || !sizes) {
            if (root) DestroyMenu(root);
            if (sizes) DestroyMenu(sizes);
            return;
        }
        for (size_t i = 0; i < std::size(scales); ++i) {
            auto caption = std::to_wstring(scales[i]) + L"%";
            AppendMenuW(sizes, MF_STRING | (session.game.scale == scales[i] ? MF_CHECKED : 0), scaleId + i, caption.c_str());
        }
        AppendMenuW(root, MF_STRING, shopId, L"后厨");
        AppendMenuW(root, MF_STRING | (!rawReady ? MF_GRAYED : 0), pauseId,
            session.game.paused ? L"继续炒饭" : L"暂停炒饭");
        AppendMenuW(root, MF_STRING | (passThrough ? MF_CHECKED : 0) | (!trayReady ? MF_GRAYED : 0),
            passthroughId, L"完全鼠标穿透");
        AppendMenuW(root, MF_POPUP, reinterpret_cast<UINT_PTR>(sizes), L"缩放");
        AppendMenuW(root, MF_STRING, resetId, L"移回屏幕右下角");
        AppendMenuW(root, MF_STRING, licenseId, L"开源许可");
        AppendMenuW(root, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(root, MF_STRING, quitId, L"退出");
        POINT point{};
        GetCursorPos(&point);
        SetForegroundWindow(pet);
        menuOpen=true;
        UINT command = TrackPopupMenu(root, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, pet, nullptr);
        menuOpen=false;
        DestroyMenu(root);
        PostMessageW(pet, WM_NULL, 0, 0);
        if(command==shopId)openShop();
        else if (command == pauseId) {
            session.game.paused = !session.game.paused;
            session.motion.activity = seconds();
            havePointer = false;
            session.game.dirty = true;
            session.game.save();
        } else if (command == licenseId) MessageBoxW(pet, kitchen::kurocatNotice, L"KuroCat · MIT", MB_OK);
        else if (command == passthroughId) togglePassThrough();
        else if (command == quitId) DestroyWindow(pet);
        else if (command == resetId || (command >= scaleId && command < scaleId + std::size(scales))) {
            if (command != resetId) {
                int difference = session.game.scale - scales[command - scaleId];
                session.game.x += surface.scene.width * difference / 100;
                session.game.y += surface.scene.height * difference / 100;
                session.game.scale = scales[command - scaleId];
            }
            place(command == resetId);
            session.game.dirty = true;
            session.game.save();
        }
    }

#if CATKITCHEN_ENABLE_GM
    void openGm(){
#else
    void openRestart(){
#endif
        if(!shop)return;
        session.motion.season(seconds(),-1);havePointer=false;
        if(!gm){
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
#if CATKITCHEN_ENABLE_GM
            gm=CreateWindowExW(WS_EX_TOOLWINDOW,gmClass,L"GM",style,x,y,width,height,shop,nullptr,instance,this);
#else
            gm=CreateWindowExW(WS_EX_TOOLWINDOW,restartClass,L"重新开始",style,x,y,width,height,shop,nullptr,instance,this);
#endif
            if(gm){
                gmFont=CreateFontW(-int(std::lround(15*scale)),0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                    OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,ui_font::name());
                auto control=[&](const wchar_t* type,const wchar_t* label,DWORD flags,int y,int height,UINT id){
                    return child(gm,type,label,flags,int(std::lround(18*scale)),int(std::lround(y*scale)),int(std::lround(284*scale)),int(std::lround(height*scale)),id,gmFont);
                };
#if CATKITCHEN_ENABLE_GM
                control(L"STATIC",L"",SS_LEFT,17,26,gmBalanceId);
                control(L"BUTTON",L"重置存档，重新开始",BS_PUSHBUTTON|WS_TABSTOP,56,34,gmResetId);
                control(L"BUTTON",L"加 1000 金币",BS_PUSHBUTTON|WS_TABSTOP,102,34,gmAddCoinsId);
#else
                control(L"STATIC",L"从初始状态重新玩，会清空本版进度。",SS_LEFT,23,42,0);
                control(L"BUTTON",L"重新开始",BS_PUSHBUTTON|WS_TABSTOP,88,34,restartId);
#endif
            }
        }
        if(gm){updateGm();ShowWindow(gm,SW_SHOWNORMAL);SetForegroundWindow(gm);
#if CATKITCHEN_ENABLE_GM
            SetFocus(GetDlgItem(gm,gmAddCoinsId));
#else
            SetFocus(GetDlgItem(gm,restartId));
#endif
        }
    }

    void openShop(){
        tossHeld.clear();
        session.motion.season(seconds(),-1);havePointer=false;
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
            shop=CreateWindowExW(WS_EX_TOOLWINDOW,shopClass,L"猫猫炒炒炒 · 后厨",style,
                                 x,y,width,height,pet,nullptr,instance,this);
        }
        if(shop){kitchenScroll.jump(kitchenUI.scroll);updateShop();ShowWindow(shop,SW_SHOWNORMAL);SetForegroundWindow(shop);SetFocus(shop);}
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
        if(param==VK_ESCAPE){if(!app->kitchenUI.foodSearch.empty())SetWindowTextW(window,L"");else SetFocus(app->shop);return 0;}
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
            if(app->kitchenUI.search(query)){app->stopKitchenScroll();app->kitchenScroll.jump(0);app->updateShop();}
            return 0;
        }
        break;
    case WM_CTLCOLOREDIT:
        if(reinterpret_cast<HWND>(data)==app->ingredientSearch){SetTextColor(reinterpret_cast<HDC>(param),RGB(81,68,58));SetBkColor(reinterpret_cast<HDC>(param),RGB(255,252,242));return reinterpret_cast<LRESULT>(app->searchBrush);}break;
    case WM_LBUTTONDOWN:app->stopKitchenScroll();SetFocus(window);return 0;
    case WM_LBUTTONDBLCLK:
        app->stopKitchenScroll();
        if(backkitchen::inside(Gdiplus::RectF(22,15,70,36),short(LOWORD(data))/app->kitchenScale,short(HIWORD(data))/app->kitchenScale)){
#if CATKITCHEN_ENABLE_GM
            app->openGm();
#else
            app->openRestart();
#endif
        }
        return 0;
    case WM_LBUTTONUP:{
        const auto client=app->kitchenClient();
        app->stopKitchenScroll();
        float y=short(HIWORD(data))/app->kitchenScale;
        if(y>=app->kitchenUI.top(app->session.game) && y<client.cy-48)
            y+=float(app->kitchenScroll.position-app->kitchenUI.scroll);
        const bool changed=app->kitchenUI.click(app->session.game,short(LOWORD(data))/app->kitchenScale,y,client.cx,client.cy);
        app->kitchenChanged(changed);return 0;
    }
    case WM_MOUSEWHEEL:{
        if(app->session.game.kitchenTab==4){app->kitchenUI.flipRegion(app->session.game,short(HIWORD(param))<0?1:-1);app->kitchenChanged(true);return 0;}
        app->queueKitchenScroll(-double(short(HIWORD(param)))*54/WHEEL_DELTA);return 0;
    }
    case WM_VSCROLL:{
        const auto client=app->kitchenClient();int change=0;bool direct=false;
        int target=app->kitchenUI.scroll;
        switch(LOWORD(param)){
        case SB_LINEUP:change=-42;break;case SB_LINEDOWN:change=42;break;
        case SB_PAGEUP:change=-int(client.cy-210);break;case SB_PAGEDOWN:change=int(client.cy-210);break;
        case SB_TOP:target=0;direct=true;break;
        case SB_BOTTOM:target=app->kitchenUI.maximum(app->session.game,client.cy);direct=true;break;
        case SB_THUMBPOSITION:case SB_THUMBTRACK:{
            SCROLLINFO info{sizeof(info),SIF_TRACKPOS};GetScrollInfo(window,SB_VERT,&info);target=info.nTrackPos;direct=true;break;}
        }
        if(direct)app->jumpKitchenScroll(target);else if(change)app->queueKitchenScroll(change);
        return 0;
    }
    case WM_KEYDOWN:case WM_SYSKEYDOWN:{
        if(app->recordKey(param,data) || app->captureBlock)return 0;
        if(app->session.game.kitchenTab==5 && app->session.game.controls.usesKeyboard() &&
           app->session.game.controls.key.matches(unsigned(param),unsigned((data>>16)&255),(data&(LPARAM(1)<<24))?RI_KEY_E0:0))return 0;
        if(param==VK_ESCAPE){DestroyWindow(window);return 0;}
        const auto client=app->kitchenClient();
        if(param==VK_PRIOR || param==VK_NEXT){app->queueKitchenScroll(param==VK_NEXT?int(client.cy-210):-int(client.cy-210));return 0;}
        app->stopKitchenScroll();
        const bool changed=app->kitchenUI.key(app->session.game,param,client.cy);
        app->kitchenChanged(changed);return 0;
    }
    case WM_KEYUP:case WM_SYSKEYUP:
        if(app->captureBlock && app->blockedKey.matches(unsigned(param),unsigned((data>>16)&255),(data&(LPARAM(1)<<24))?RI_KEY_E0:0)){app->captureBlock=false;return 0;}
        break;
    case WM_KILLFOCUS:
        if(app->kitchenUI.capturingKey){app->kitchenUI.capturingKey=false;app->kitchenUI.note=L"已取消改键，保留原按键。";app->updateShop();}return 0;
    case WM_TIMER:
        if(param==kitchenScrollTimer){app->advanceKitchenScroll(seconds());return 0;}
        break;
    case WM_DESTROY:app->releaseIngredientSearch();app->kitchenUI.capturingKey=false;app->stopKitchenScroll();app->kitchenCache.clear();app->shop=nullptr;return 0;
    }
    return DefWindowProcW(window,msg,param,data);
}

#if CATKITCHEN_ENABLE_GM
LRESULT CALLBACK gmProc(HWND window,UINT msg,WPARAM param,LPARAM data){
#else
LRESULT CALLBACK restartProc(HWND window,UINT msg,WPARAM param,LPARAM data){
#endif
    App* app=context(window,msg,data);
    if(!app)return DefWindowProcW(window,msg,param,data);
    switch(msg){
    case WM_CREATE:app->gm=window;return 0;
    case WM_ACTIVATE:if(LOWORD(param)!=WA_INACTIVE)app->updateGm();return 0;
    case WM_COMMAND:
        if(HIWORD(param)!=BN_CLICKED)break;
#if CATKITCHEN_ENABLE_GM
        if(LOWORD(param)==gmAddCoinsId){
            if(!app->addGmCoins())MessageBoxW(window,L"金币未能保存，请稍后再试。",L"GM",MB_OK|MB_ICONERROR);
            return 0;
        }
        if(LOWORD(param)==gmResetId){
#else
        if(LOWORD(param)==restartId){
#endif
            if(MessageBoxW(window,L"这会清空金币、购买物品、图鉴和当前锅，回到初始状态。\n确定重新开始吗？",L"重新开始",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)==IDYES)
                if(!app->restartGame())MessageBoxW(window,L"存档未能保存，请稍后再试。",L"重新开始",MB_OK|MB_ICONERROR);
            return 0;
        }
        break;
    case WM_KEYDOWN:if(param==VK_ESCAPE){DestroyWindow(window);return 0;}break;
    case WM_DESTROY:
        app->gm=nullptr;if(app->gmFont){DeleteObject(app->gmFont);app->gmFont=nullptr;}
        return 0;
    }
    return DefWindowProcW(window,msg,param,data);
}

LRESULT CALLBACK petProc(HWND window, UINT msg, WPARAM param, LPARAM data) {
    App* app = context(window, msg, data);
    if (!app) return DefWindowProcW(window, msg, param, data);
    if (msg == app->taskbarCreated) {
        app->addTray();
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
            for(auto it=app->tossHeld.begin();it!=app->tossHeld.end();)if(std::get<0>(*it)==device)it=app->tossHeld.erase(it);else ++it;
            for (auto it = app->pressed.begin(); it != app->pressed.end();) {
                if (std::get<0>(*it) == static_cast<std::uintptr_t>(data)) it = app->pressed.erase(it);
                else ++it;
            }
        }
        return 0;
    case WM_RBUTTONUP:
        app->menu();
        return 0;
    case trayMessage:
        if (data == WM_RBUTTONUP || data == WM_LBUTTONUP) app->menu();
        return 0;
    case WM_LBUTTONDOWN:{
        int id=app->surface.ingredientAt(app->session.game,short(LOWORD(data)),short(HIWORD(data)));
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
            MessageBoxW(nullptr, L"这次进度未能写入存档。", appName, MB_OK | MB_ICONWARNING);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, msg, param, data);
}

int run(HINSTANCE instance) {
    SetProcessDPIAware();
    WNDCLASSW type{};
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpfnWndProc = petProc;
    type.lpszClassName = petClass;
    if (!RegisterClassW(&type)) return 1;
    type.lpfnWndProc = shopProc;
    type.lpszClassName = shopClass;
    type.style=CS_DBLCLKS;
    if (!RegisterClassW(&type)) return 1;
#if CATKITCHEN_ENABLE_GM
    type.lpfnWndProc=gmProc;type.lpszClassName=gmClass;type.style=0;
#else
    type.lpfnWndProc=restartProc;type.lpszClassName=restartClass;type.style=0;
#endif
    type.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_BTNFACE+1);
    if(!RegisterClassW(&type))return 1;

    App app(instance);
    app.pet = CreateWindowExW(WS_EX_LAYERED | WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        petClass, appName, WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, instance, &app);
    if (!app.pet) return 1;

    app.session.motion.activity = seconds();
    app.place();
    ShowWindow(app.pet, SW_SHOWNOACTIVATE);
    app.addTray();
    RAWINPUTDEVICE input[]={{0x01,0x06,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,app.pet},{0x01,0x02,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,app.pet}};
    app.rawReady=RegisterRawInputDevices(input,2,sizeof(RAWINPUTDEVICE))!=FALSE;
    if(!app.rawReady)app.rawReady=RegisterRawInputDevices(input,1,sizeof(RAWINPUTDEVICE))!=FALSE;
    if (!app.rawReady)
        MessageBoxW(nullptr, L"无法注册键盘输入。请退出桌宠后重新打开。", appName, MB_OK | MB_ICONWARNING);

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
    HANDLE singleton = CreateMutexW(nullptr, FALSE, L"Local\\CatsWok");
    if (!singleton) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(singleton);
        MessageBoxW(nullptr, L"猫猫已经在桌面上开工了。可以右键猫猫或托盘图标打开菜单。", appName,
            MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    ULONG_PTR graphics = 0;
    Gdiplus::GdiplusStartupInput settings;
    if (Gdiplus::GdiplusStartup(&graphics, &settings, nullptr) != Gdiplus::Ok) {
        CloseHandle(singleton);
        return 1;
    }
    int status = 1;
    try {
        status = run(instance);
    } catch (const std::exception&) {
        MessageBoxW(nullptr,L"无法打开游戏数据目录，请检查文件权限。",appName,MB_OK|MB_ICONERROR);
    }
    Gdiplus::GdiplusShutdown(graphics);
    CloseHandle(singleton);
    return status;
}
