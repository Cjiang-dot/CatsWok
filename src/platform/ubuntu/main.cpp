#include "core/messages.h"
#include "core/save_location.h"
#include "scene/desktop_controls.h"
#include "scene/pet_view.h"
#include <gtk/gtk.h>
#include "x11_input.h"
#include "login_startup.h"
#include <cstdio>
#include <set>

namespace {

double seconds() { return g_get_monotonic_time() / 1.e6; }

player_files::Location saveLocation() {
    if (const char* dir = g_getenv("CATSWOK_DATA_DIR"); dir && *dir)
        return {std::filesystem::absolute(dir)};
    std::filesystem::path data(g_get_user_data_dir());
    if (!data.is_absolute()) {
        const char* home = g_get_home_dir();
        if (!home || !g_path_is_absolute(home)) throw std::runtime_error(msg::userDataDirectoryUnavailable.utf8());
        data = std::filesystem::path(home) / ".local/share";
    }
    return {data / "CatsWok"};
}

unsigned binding(guint sym) {
    guint upper = gdk_keyval_to_upper(sym);
    if ((upper >= 'A' && upper <= 'Z') || (upper >= '0' && upper <= '9')) return upper;
    if (sym >= GDK_KEY_F1 && sym <= GDK_KEY_F24) return 0x70 + sym - GDK_KEY_F1;
    switch (sym) {
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: return keycode::enter;
    case GDK_KEY_Escape: return keycode::escape;
    case GDK_KEY_space: return keycode::space;
    case GDK_KEY_Left: return keycode::left;
    case GDK_KEY_Up: return keycode::up;
    case GDK_KEY_Right: return keycode::right;
    case GDK_KEY_Down: return keycode::down;
    case GDK_KEY_Shift_L: case GDK_KEY_Shift_R: return 0x10;
    case GDK_KEY_Control_L: case GDK_KEY_Control_R: return 0x11;
    case GDK_KEY_Alt_L: case GDK_KEY_Alt_R: return 0x12;
    case GDK_KEY_Tab: return 0x09;
    case GDK_KEY_BackSpace: return 0x08;
    case GDK_KEY_Delete: return 0x2e;
    case GDK_KEY_Home: return 0x24;
    case GDK_KEY_End: return 0x23;
    case GDK_KEY_semicolon: return 0xba;
    case GDK_KEY_equal: return 0xbb;
    case GDK_KEY_comma: return 0xbc;
    case GDK_KEY_minus: return 0xbd;
    case GDK_KEY_period: return 0xbe;
    case GDK_KEY_slash: return 0xbf;
    case GDK_KEY_grave: return 0xc0;
    case GDK_KEY_bracketleft: return 0xdb;
    case GDK_KEY_backslash: return 0xdc;
    case GDK_KEY_bracketright: return 0xdd;
    case GDK_KEY_apostrophe: return 0xde;
    default: return 0;
    }
}

unsigned mouseBit(unsigned button) {
    switch (button) { case 1: return 1; case 2: return 4; case 3: return 2; default: return 0; }
}

struct App {
    player_files::Profile files{saveLocation()};
    kitchen::Session session{files.save};
    desktop::Controls controls{session};
    X11Input input{gdk_display_get_default()};
    art::NoodleVisuals noodles;
    art::PetWindowLayout windowLayout;
    art::ObsViewport obsViewport;
    std::unique_ptr<cairo_surface_t,decltype(&cairo_surface_destroy)> obsSurface{nullptr,cairo_surface_destroy};
    art::SceneLayout scene=art::sceneLayout(session.game);
    GtkWidget *pet=nullptr, *canvas=nullptr, *shop=nullptr, *page=nullptr, *search=nullptr, *menu=nullptr;
    GtkWidget *toolsWindow=nullptr, *toolsDescription=nullptr;
    GtkWidget* obsControl=nullptr;
    GtkStatusIcon* tray=nullptr;
    guint timer=0,restoreObsTimer=0;
    int pixelWidth=0, pixelHeight=0;
    bool menuOpen=false, modalOpen=false, havePointer=false, inCanvas=false, dragging=false;
    double lastX=0, lastY=0, localX=0, localY=0;
    kitchen::Vec delta{};
    std::set<std::pair<int,unsigned>> pressed;

    ~App() {
        if(restoreObsTimer)g_source_remove(restoreObsTimer);
        if(tray){
            g_signal_handlers_disconnect_by_data(tray,this);
            g_object_unref(tray);
        }
    }

    int width() const { return gtk_widget_get_allocated_width(page); }
    int height() const { return gtk_widget_get_allocated_height(page); }
    art::PetViewport viewport() const {
        if (!gtk_widget_get_mapped(pet)) return {scene,float(pixelWidth),float(pixelHeight)};
        return {scene, float(gtk_widget_get_allocated_width(canvas)), float(gtk_widget_get_allocated_height(canvas))};
    }
    bool shopVisible() const { return gtk_widget_get_visible(shop); }
    bool focused(GtkWidget* window) const {
        return window && gtk_widget_get_mapped(window) &&
            (gtk_window_is_active(GTK_WINDOW(window)) || gtk_window_has_toplevel_focus(GTK_WINDOW(window)));
    }
    desktop::Focus keyFocus() const {
        if(menuOpen || modalOpen || dragging || focused(toolsWindow))return desktop::Focus::menu;
        if(focused(shop))return gtk_widget_has_focus(search)?desktop::Focus::textField:desktop::Focus::kitchen;
        return desktop::Focus::play;
    }
    bool localFocus() const { return focused(pet) || focused(shop) || focused(toolsWindow) || focused(obsControl); }
    bool overWindow(GtkWidget* widget,int x,int y) const {
        if (!widget || !gtk_widget_get_mapped(widget)) return false;
        int u,v; gdk_window_get_origin(gtk_widget_get_window(widget),&u,&v);
        return x>=u && x<u+gtk_widget_get_allocated_width(widget) && y>=v && y<v+gtk_widget_get_allocated_height(widget);
    }

    void refresh() {
        const bool visible=session.game.kitchenTab==2;
        gtk_widget_set_visible(search,visible);
        if (visible) {
            const auto box=controls.kitchen.searchBox(width());
            gtk_widget_set_margin_start(search,int(box.X));
            gtk_widget_set_margin_top(search,int(box.Y));
            gtk_widget_set_size_request(search,int(box.Width),int(box.Height));
            const auto value=cairodraw::utf8(controls.kitchen.foodSearch.c_str());
            if(value!=gtk_entry_get_text(GTK_ENTRY(search))) gtk_entry_set_text(GTK_ENTRY(search),value.c_str());
        }
        gtk_widget_queue_draw(page);
        if(toolsDescription)
            gtk_label_set_text(GTK_LABEL(toolsDescription),cairodraw::utf8(desktop::tools::description(session.game).c_str()).c_str());
    }
    void openShop() {
        controls.openPanel(seconds());
        gtk_widget_show(shop);
        gtk_window_present(GTK_WINDOW(shop));
        gtk_widget_grab_focus(page);
        refresh();
    }
    void resizePet() {
        const float scale=session.game.scale/100.f;
        const int w=int(std::lround(scene.width*scale)), h=int(std::lround(scene.height*scale));
        if (w==pixelWidth && h==pixelHeight) return;
        pixelWidth=w; pixelHeight=h;
        gtk_widget_set_size_request(canvas,w,h);
        gtk_window_resize(GTK_WINDOW(pet),w,h);
    }
    void tick() {
        int rootX=0,rootY=0,x=0,y=0;
        auto& game=session.game;
        const bool sampled=input.pointer(pet,game.x,game.y,rootX,rootY,x,y);
        const bool overShop=sampled && (overWindow(shop,rootX,rootY) || overWindow(toolsWindow,rootX,rootY) ||
                                       overWindow(obsControl,rootX,rootY));
        input.poll([&](int device,unsigned raw,guint sym,bool down) {
            const unsigned code=binding(sym);
            const auto id=std::make_pair(device,raw);
            if (!down) {pressed.erase(id);controls.release(code,device);return;}
            if (!localFocus() && !menuOpen && !modalOpen && pressed.insert(id).second)
                controls.press(code,keyFocus(),seconds(),0,device);
        },[&](unsigned button) {
            const auto focus=(overShop || overWindow(pet,rootX,rootY))?desktop::Focus::menu:keyFocus();
            controls.mouseButton(mouseBit(button),focus,seconds());
        });
        kitchen::FrameInput frame;
        if (sampled) {
            if (havePointer) delta={float(rootX-lastX),float(rootY-lastY)};
            lastX=rootX; lastY=rootY; havePointer=true; localX=x; localY=y;
        }
        if(sampled || inCanvas)
            frame.gazeFromEyes=viewport().gaze(localX,localY);
        if(!menuOpen && !modalOpen && !overShop && !dragging && !focused(toolsWindow) && !controls.kitchen.capturingKey && !controls.kitchen.trayMode(game)) frame.pointerDelta=delta;
        frame.tossKeyHeld=controls.holdingToss(keyFocus());
        delta={};
        const double t=seconds();
        if(shopVisible() && controls.kitchen.tickTrayEffects(game,t))refresh();
        if(session.step(t,frame) && shopVisible()) refresh();
        auto next=windowLayout.update(session.game,session.motion);
        if((scene.offsetX!=next.offsetX || scene.offsetY!=next.offsetY) && game.x!=INT_MIN){
            const float scale=game.scale/100.f;
            const int left=game.x+int(std::lround((scene.offsetX-next.offsetX)*scale));
            const int top=game.y+int(std::lround((scene.offsetY-next.offsetY)*scale));
            if(game.obsMode==kitchen::ObsMode::only)session.setWindowPosition(left,top);
            gtk_window_move(GTK_WINDOW(pet),left,top);
        }
        scene=next;
        resizePet();
        if(gtk_widget_get_mapped(pet))gtk_widget_queue_draw(canvas);
        if(session.obs.hasClients())renderObs();
    }
    void renderObs() {
        const auto view=obsViewport.update(session.game);
        const int w=int(view.width),h=int(view.height);
        if(!obsSurface || w!=cairo_image_surface_get_width(obsSurface.get()) ||
                          h!=cairo_image_surface_get_height(obsSurface.get()))
            obsSurface.reset(cairo_image_surface_create(CAIRO_FORMAT_ARGB32,w,h));
        auto* surface=obsSurface.get();
        if(cairo_surface_status(surface)!=CAIRO_STATUS_SUCCESS)return;
        auto* context=cairo_create(surface);
        cairodraw::Graphics graphics(context);
        graphics.Clear(cairodraw::Color(0,0,0,0));
        view.draw(graphics,session.game,session.motion,noodles,-1);
        cairo_destroy(context);
        cairo_surface_flush(surface);
        session.obs.publishPremultipliedBGRA(cairo_image_surface_get_data(surface),w,h,
                                            cairo_image_surface_get_stride(surface));
    }
    bool key(GtkWidget* window,GdkEventKey* event) {
        guint sym=event->keyval;
        // Use the unshifted key consistently for press, release and legacy bindings.
        gdk_keymap_translate_keyboard_state(gdk_keymap_get_for_display(gdk_display_get_default()),
            event->hardware_keycode,GdkModifierType(0),event->group,&sym,nullptr,nullptr,nullptr);
        const auto code=binding(sym);
        const auto id=std::make_pair(-1,unsigned(event->hardware_keycode));
        if (event->type==GDK_KEY_RELEASE) {pressed.erase(id);controls.release(code);return false;}
        if (menuOpen || modalOpen) return false;
        const bool inShop=window==shop;
        if(inShop && gtk_widget_has_focus(search)) {
            if(code==keycode::escape) {gtk_entry_set_text(GTK_ENTRY(search),"");gtk_widget_grab_focus(page);return true;}
            return false;
        }
        if(!pressed.insert(id).second) return true;
        if(inShop && code==keycode::escape && !controls.kitchen.capturingKey) {
            if(controls.kitchen.exitTrayMode(session.game))refresh();else {gtk_widget_hide(shop);controls.cancelInput();}return true;
        }
        const bool used=controls.press(code,inShop?desktop::Focus::kitchen:desktop::Focus::play,seconds(),height());
        if(inShop)refresh();
        return used;
    }
    void attachKeys(GtkWidget* window) {
        g_signal_connect(window,"key-press-event",reinterpret_cast<GCallback>(+[](GtkWidget* w,GdkEventKey* e,App* a)->gboolean{return a->key(w,e);}),this);
        g_signal_connect(window,"key-release-event",reinterpret_cast<GCallback>(+[](GtkWidget* w,GdkEventKey* e,App* a)->gboolean{return a->key(w,e);}),this);
        g_signal_connect(window,"focus-out-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventFocus*,App* a)->gboolean{
            a->pressed.clear();a->controls.cancelInput();return FALSE;
        }),this);
    }
    void createShop() {
        shop=gtk_window_new(GTK_WINDOW_TOPLEVEL); gtk_window_set_title(GTK_WINDOW(shop),msg::kitchenTitle.utf8());
        gtk_window_set_default_size(GTK_WINDOW(shop),820,650);
        GtkWidget* overlay=gtk_overlay_new();
        gtk_container_add(GTK_CONTAINER(shop),overlay);
        page=gtk_drawing_area_new(); gtk_widget_set_size_request(page,750,500);
        gtk_widget_set_can_focus(page,TRUE);
        gtk_container_add(GTK_CONTAINER(overlay),page);
        search=gtk_search_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(search),msg::searchIngredients.utf8());
        gtk_widget_set_halign(search,GTK_ALIGN_START);gtk_widget_set_valign(search,GTK_ALIGN_START);
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay),search);
        gtk_widget_show_all(overlay);
        gtk_widget_add_events(page,GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK|GDK_POINTER_MOTION_MASK|GDK_SCROLL_MASK|GDK_SMOOTH_SCROLL_MASK);
        g_signal_connect(page,"draw",reinterpret_cast<GCallback>(+[](GtkWidget*,cairo_t* cr,App* a)->gboolean{
            cairodraw::Graphics g(cr);a->controls.kitchen.paint(g,a->session.game,a->width(),a->height());return TRUE;
        }),this);
        g_signal_connect(page,"size-allocate",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkRectangle*,App* a){a->refresh();}),this);
        g_signal_connect(page,"button-press-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button==3 && e->type==GDK_BUTTON_PRESS){
                if(!a->controls.kitchen.trayRightClick(a->session.game,e->x,e->y,a->width(),a->height()))return FALSE;
                a->refresh();return TRUE;
            }
            if(e->button!=1)return FALSE;
            if(e->type==GDK_2BUTTON_PRESS && backkitchen::onToolsTitle(e->x,e->y)){a->openTools();return TRUE;}
            if(e->type!=GDK_BUTTON_PRESS)return FALSE;
            gtk_widget_grab_focus(a->page);
            a->controls.kitchen.pointerDown(a->session.game,e->x,e->y,a->width(),a->height(),seconds());a->refresh();return TRUE;
        }),this);
        g_signal_connect(page,"motion-notify-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventMotion* e,App* a)->gboolean{
            if(a->controls.kitchen.pointerMove(a->session.game,e->x,e->y,a->width(),a->height(),seconds()))a->refresh();return TRUE;
        }),this);
        g_signal_connect(page,"button-release-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button!=1)return FALSE;
            if(backkitchen::onToolsTitle(e->x,e->y) && a->focused(a->toolsWindow))return TRUE;
            a->controls.pointerUp(e->x,e->y,a->width(),a->height(),seconds());a->refresh();return TRUE;
        }),this);
        g_signal_connect(page,"scroll-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventScroll* e,App* a)->gboolean{
            int amount=e->direction==GDK_SCROLL_SMOOTH?int(std::lround(e->delta_y*40)):(e->direction==GDK_SCROLL_DOWN?54:-54);
            a->controls.scroll(amount,a->height());gtk_widget_queue_draw(a->page);return TRUE;
        }),this);
        g_signal_connect(search,"changed",reinterpret_cast<GCallback>(+[](GtkEditable* entry,App* a){
            const char* value=gtk_entry_get_text(GTK_ENTRY(entry));
            std::wstring query;
            for(const char* p=value;*p;p=g_utf8_next_char(p))query.push_back(wchar_t(g_utf8_get_char(p)));
            a->controls.kitchen.search(std::move(query));gtk_widget_queue_draw(a->page);
        }),this);
        g_signal_connect(search,"activate",reinterpret_cast<GCallback>(+[](GtkEntry*,App* a){gtk_widget_grab_focus(a->page);}),this);
        g_signal_connect(shop,"delete-event",G_CALLBACK(gtk_widget_hide_on_delete),nullptr);
        g_signal_connect(shop,"hide",reinterpret_cast<GCallback>(+[](GtkWidget*,App* a){
            if(a->toolsWindow)gtk_widget_hide(a->toolsWindow);
            a->controls.cancelInput();
            a->controls.kitchen.exitTrayMode(a->session.game);
        }),this);
        attachKeys(shop);
    }
    void addItem(const char* label,void(*action)(GtkMenuItem*,App*)) {
        GtkWidget* item=gtk_menu_item_new_with_label(label);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),item);
        g_signal_connect(item,"activate",G_CALLBACK(action),this);
    }
    int runDialog(GtkWidget* dialog) {
        controls.cancelInput();
        modalOpen=true;
        const int response=gtk_dialog_run(GTK_DIALOG(dialog));
        gtk_widget_destroy(dialog);
        modalOpen=false;
        havePointer=false;
        return response;
    }
    GtkWindow* dialogOwner() const {
        for(auto window:{toolsWindow,shop,obsControl,pet})
            if(window && gtk_widget_get_visible(window))return GTK_WINDOW(window);
        return nullptr;
    }
    void performTool(kitchen::ToolAction action) {
        auto* owner=dialogOwner();
        const auto result=controls.tool(action,seconds(),[&] {
            auto* dialog=gtk_message_dialog_new(owner,GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,GTK_BUTTONS_NONE,
                "%s",desktop::tools::confirmMessage.utf8());
            gtk_window_set_title(GTK_WINDOW(dialog),desktop::tools::confirmTitle.utf8());
            gtk_dialog_add_buttons(GTK_DIALOG(dialog),desktop::tools::cancel.utf8(),GTK_RESPONSE_CANCEL,
                desktop::tools::confirmButton.utf8(),GTK_RESPONSE_ACCEPT,nullptr);
            gtk_dialog_set_default_response(GTK_DIALOG(dialog),GTK_RESPONSE_CANCEL);
            return runDialog(dialog)==GTK_RESPONSE_ACCEPT;
        });
        if(result==kitchen::ToolResult::saveFailed) {
            auto* error=gtk_message_dialog_new(owner,GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,GTK_BUTTONS_CLOSE,
                "%s",desktop::tools::saveError.utf8());
            runDialog(error);
        }
        if(result!=kitchen::ToolResult::applied)return;
        if(action==kitchen::ToolAction::restart){
            noodles={};pressed.clear();havePointer=false;delta={};
            setObsMode(session.game.obsMode);
        }
        refresh();
    }
    void openTools() {
        controls.openPanel(seconds());
        if(!toolsWindow) {
            toolsWindow=gtk_window_new(GTK_WINDOW_TOPLEVEL);
            gtk_window_set_title(GTK_WINDOW(toolsWindow),desktop::tools::title.utf8());
            gtk_window_set_transient_for(GTK_WINDOW(toolsWindow),GTK_WINDOW(shop));
            gtk_window_set_position(GTK_WINDOW(toolsWindow),GTK_WIN_POS_CENTER_ON_PARENT);
            gtk_window_set_default_size(GTK_WINDOW(toolsWindow),320,-1);
            auto* box=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
            gtk_container_set_border_width(GTK_CONTAINER(box),15);
            gtk_container_add(GTK_CONTAINER(toolsWindow),box);
            toolsDescription=gtk_label_new(nullptr);
            gtk_box_pack_start(GTK_BOX(box),toolsDescription,FALSE,FALSE,0);
            auto button=[&](i18n::Message caption,kitchen::ToolAction action) {
                auto* item=gtk_button_new_with_label(caption.utf8());
                gtk_box_pack_start(GTK_BOX(box),item,FALSE,FALSE,0);
                g_object_set_data(G_OBJECT(item),"action",GINT_TO_POINTER(int(action)));
                g_signal_connect(item,"clicked",reinterpret_cast<GCallback>(+[](GtkButton* b,App* app){
                    app->performTool(kitchen::ToolAction(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b),"action"))));
                }),this);
            };
            button(desktop::tools::restart,kitchen::ToolAction::restart);
            if constexpr(kitchen::debugTools)button(desktop::tools::addCoins,kitchen::ToolAction::addCoins);
            g_signal_connect(toolsWindow,"delete-event",G_CALLBACK(gtk_widget_hide_on_delete),nullptr);
            g_signal_connect(toolsWindow,"key-press-event",reinterpret_cast<GCallback>(+[](GtkWidget* w,GdkEventKey* e,gpointer)->gboolean{
                if(e->keyval!=GDK_KEY_Escape)return FALSE;
                gtk_widget_hide(w);return TRUE;
            }),nullptr);
        }
        refresh();gtk_widget_show_all(toolsWindow);gtk_window_present(GTK_WINDOW(toolsWindow));
    }
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    bool trayEmbedded() const { return tray && gtk_status_icon_is_embedded(tray); }
    void createTray() {
        const auto iconPath=plugins::builtinDirectory()/"catswok-icon.ico";
        auto* icon=gdk_pixbuf_new_from_file(iconPath.c_str(),nullptr);
        if(icon){
            gtk_window_set_default_icon(icon);
            tray=gtk_status_icon_new_from_pixbuf(icon);
            g_object_unref(icon);
        }else{
            tray=gtk_status_icon_new_from_icon_name("applications-games");
        }
        gtk_status_icon_set_title(tray,msg::appTitle.utf8());
        gtk_status_icon_set_tooltip_text(tray,msg::appTitle.utf8());
        g_signal_connect(tray,"popup-menu",G_CALLBACK(+[](GtkStatusIcon* icon,guint button,guint time,App* a){
            a->preparePopup(true);
            gtk_menu_popup(GTK_MENU(a->menu),nullptr,nullptr,gtk_status_icon_position_menu,icon,button,time);
        }),this);
        g_signal_connect(tray,"notify::embedded",G_CALLBACK(+[](GObject*,GParamSpec*,App* a){
            if(!a->restoreObsTimer)a->syncObsVisibility();
        }),this);
        gtk_status_icon_set_visible(tray,TRUE);
    }
    G_GNUC_END_IGNORE_DEPRECATIONS

    void copyObsUrl() const {
        const auto url=session.obs.url();
        if(!url.empty()){
            auto* clipboard=gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
            gtk_clipboard_set_text(clipboard,url.c_str(),-1);
            gtk_clipboard_store(clipboard);
        }
    }

    void createObsControl() {
        obsControl=gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_title(GTK_WINDOW(obsControl),msg::obsControlTitle.utf8());
        gtk_window_set_resizable(GTK_WINDOW(obsControl),FALSE);
        gtk_container_set_border_width(GTK_CONTAINER(obsControl),12);
        gtk_widget_add_events(obsControl,GDK_BUTTON_PRESS_MASK);
        auto* buttons=gtk_box_new(GTK_ORIENTATION_VERTICAL,6);
        gtk_container_add(GTK_CONTAINER(obsControl),buttons);
        const auto add=[&](i18n::Message title,void(*action)(GtkButton*,App*)){
            auto* button=gtk_button_new_with_label(title.utf8());
            gtk_box_pack_start(GTK_BOX(buttons),button,FALSE,FALSE,0);
            g_signal_connect(button,"clicked",G_CALLBACK(action),this);
        };
        add(msg::obsRestoreDesktop,+[](GtkButton*,App* a){a->setObsMode(kitchen::ObsMode::both);});
        add(msg::obsCopyUrl,+[](GtkButton*,App* a){a->copyObsUrl();});
        add(msg::obsModeOff,+[](GtkButton*,App* a){a->setObsMode(kitchen::ObsMode::off);});
        g_signal_connect(obsControl,"delete-event",G_CALLBACK(+[](GtkWidget*,GdkEvent*,App* a)->gboolean{
            a->setObsMode(kitchen::ObsMode::both);return TRUE;
        }),this);
        g_signal_connect(obsControl,"button-press-event",G_CALLBACK(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button!=3)return FALSE;
            a->popup(e);return TRUE;
        }),this);
        attachKeys(obsControl);
    }

    void syncObsVisibility() {
        if(session.game.obsMode==kitchen::ObsMode::only){
            // A tray can disappear while streaming (for example when the shell restarts).
            if(!trayEmbedded()){
                if(!obsControl)createObsControl();
                gtk_widget_show_all(obsControl);
            } else if(obsControl)gtk_widget_hide(obsControl);
            if(input.x11() && gtk_widget_get_mapped(pet)){
                int x,y;
                gdk_window_get_origin(gtk_widget_get_window(pet),&x,&y);
                session.setWindowPosition(x,y);
            }
            gtk_widget_hide(pet);
        }else{
            if(obsControl)gtk_widget_hide(obsControl);
            gtk_widget_show_all(pet);
        }
    }

    void setObsMode(kitchen::ObsMode mode,bool restoring=false) {
        if(restoreObsTimer){
            g_source_remove(restoreObsTimer);
            restoreObsTimer=0;
        }
        const bool ready=session.setObsMode(mode,!restoring || trayEmbedded());
        syncObsVisibility();
        controls.cancelInput();
        havePointer=inCanvas=dragging=false;
        delta={};
        if(session.game.obsMode==kitchen::ObsMode::off)obsSurface.reset();
        if(!ready){
            auto* dialog=gtk_message_dialog_new(dialogOwner(),GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,
                                               GTK_BUTTONS_CLOSE,"%s",msg::obsStartFailed.utf8());
            runDialog(dialog);
        }
    }

    void addObsMenu() {
        auto* root=gtk_menu_item_new_with_label(msg::obsStream.utf8());
        auto* submenu=gtk_menu_new();
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(root),submenu);
        gtk_menu_shell_append(GTK_MENU_SHELL(menu),root);
        GtkRadioMenuItem* group=nullptr;
        for(int i=0;i<int(std::size(msg::obsModes));++i){
            auto* item=gtk_radio_menu_item_new_with_label_from_widget(group,msg::obsModes[i].utf8());
            group=GTK_RADIO_MENU_ITEM(item);
            gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(item),i==int(session.game.obsMode));
            g_object_set_data(G_OBJECT(item),"mode",GINT_TO_POINTER(i));
            gtk_menu_shell_append(GTK_MENU_SHELL(submenu),item);
            g_signal_connect(item,"activate",G_CALLBACK(+[](GtkCheckMenuItem* selected,App* a){
                if(gtk_check_menu_item_get_active(selected))
                    a->setObsMode(kitchen::ObsMode(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(selected),"mode"))));
            }),this);
        }
        gtk_menu_shell_append(GTK_MENU_SHELL(submenu),gtk_separator_menu_item_new());
        const auto url=session.obs.url();
        auto* copy=gtk_menu_item_new_with_label(msg::obsCopyUrl.utf8());
        gtk_widget_set_sensitive(copy,!url.empty());
        gtk_menu_shell_append(GTK_MENU_SHELL(submenu),copy);
        g_signal_connect(copy,"activate",G_CALLBACK(+[](GtkMenuItem*,App* a){a->copyObsUrl();}),this);
        if(!url.empty()){
            const auto label=msg::obsUrlLabel.format(std::wstring(url.begin(),url.end()));
            auto* state=gtk_menu_item_new_with_label(cairodraw::utf8(label.c_str()).c_str());
            gtk_widget_set_sensitive(state,FALSE);
            gtk_menu_shell_append(GTK_MENU_SHELL(submenu),state);
        }
    }

    // Two menus over one command set: the pet window offers kitchen actions, the status icon
    // offers session actions. Quit stays on both so pass-through can always be undone.
    void preparePopup(bool fromTray) {
        if(menu)gtk_widget_destroy(menu);
        menu=gtk_menu_new();
        if(fromTray){
            addItem(session.game.paused?msg::resumeCooking.utf8():msg::pauseCooking.utf8(),+[](GtkMenuItem*,App* a){
                a->controls.togglePause(seconds());a->havePointer=false;
            });
            auto* launch=gtk_check_menu_item_new_with_label(msg::launchAtLogin.utf8());
            gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(launch),login_startup::enabled());
            gtk_menu_shell_append(GTK_MENU_SHELL(menu),launch);
            g_signal_connect(launch,"activate",G_CALLBACK(+[](GtkCheckMenuItem* item,App* app){
                if(!login_startup::setEnabled(gtk_check_menu_item_get_active(item),msg::appTitle.utf8())){
                    auto* dialog=gtk_message_dialog_new(app->dialogOwner(),GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,
                        GTK_BUTTONS_CLOSE,"%s",msg::launchAtLoginFailed.utf8());
                    app->runDialog(dialog);
                }
            }),this);
            addItem(msg::startOver.utf8(),+[](GtkMenuItem*,App* a){a->performTool(kitchen::ToolAction::restart);});
            addItem(msg::openSourceLicenses.utf8(),+[](GtkMenuItem*,App* a){
                auto* dialog=gtk_message_dialog_new(a->dialogOwner(),GTK_DIALOG_MODAL,GTK_MESSAGE_OTHER,GTK_BUTTONS_CLOSE,
                    "%s",msg::openSourceLicenses.utf8());
                gtk_window_set_title(GTK_WINDOW(dialog),msg::openSourceLicenses.utf8());
                auto* scroll=gtk_scrolled_window_new(nullptr,nullptr);
                gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),GTK_POLICY_NEVER,GTK_POLICY_AUTOMATIC);
                auto* text=GTK_TEXT_VIEW(gtk_text_view_new());
                gtk_text_view_set_editable(text,FALSE);
                gtk_text_view_set_wrap_mode(text,GTK_WRAP_WORD_CHAR);
                gtk_text_buffer_set_text(gtk_text_view_get_buffer(text),cairodraw::utf8(embedded_fonts::notices().c_str()).c_str(),-1);
                gtk_container_add(GTK_CONTAINER(scroll),GTK_WIDGET(text));
                gtk_box_pack_start(GTK_BOX(gtk_dialog_get_content_area(GTK_DIALOG(dialog))),scroll,TRUE,TRUE,0);
                gtk_window_set_default_size(GTK_WINDOW(dialog),600,390);
                gtk_widget_show_all(dialog);
                a->runDialog(dialog);
            });
        }else{
            addItem(msg::kitchenTitle.utf8(),+[](GtkMenuItem*,App* a){a->openShop();});
            addItem(msg::trayLayoutTitle.utf8(),+[](GtkMenuItem*,App* a){a->controls.kitchen.openTrayEditor(a->session.game);a->openShop();});
            GtkWidget* sizes=gtk_menu_new();
            GtkWidget* scaleItem=gtk_menu_item_new_with_label(msg::scale.utf8());
            gtk_menu_item_set_submenu(GTK_MENU_ITEM(scaleItem),sizes);gtk_menu_shell_append(GTK_MENU_SHELL(menu),scaleItem);
            for(int n:kitchen::windowScales){
                GtkWidget* item=gtk_menu_item_new_with_label(cairodraw::utf8(msg::percent.format(n).c_str()).c_str());
                g_object_set_data(G_OBJECT(item),"scale",GINT_TO_POINTER(n));
                gtk_menu_shell_append(GTK_MENU_SHELL(sizes),item);
                g_signal_connect(item,"activate",reinterpret_cast<GCallback>(+[](GtkMenuItem* it,App* a){
                    a->session.setScale(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(it),"scale")));
                    a->resizePet();
                }),this);
            }
            addObsMenu();
        }
        addItem(msg::quit.utf8(),+[](GtkMenuItem*,App* a){gtk_widget_destroy(a->pet);});
        g_signal_connect(menu,"deactivate",reinterpret_cast<GCallback>(+[](GtkMenuShell*,App* a){a->menuOpen=false;a->havePointer=false;}),this);
        controls.cancelInput();menuOpen=true;
        gtk_widget_show_all(menu);
    }
    void popup(GdkEventButton* event) {
        preparePopup(false);
        gtk_menu_popup_at_pointer(GTK_MENU(menu),reinterpret_cast<GdkEvent*>(event));
    }
    void start() {
        pet=gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_title(GTK_WINDOW(pet),msg::appTitle.utf8());
        gtk_window_set_decorated(GTK_WINDOW(pet),FALSE);
        gtk_window_set_keep_above(GTK_WINDOW(pet),TRUE);
        gtk_widget_set_app_paintable(pet,TRUE);
        GdkScreen* screen=gtk_widget_get_screen(pet);
        if (auto* rgba=gdk_screen_get_rgba_visual(screen)) gtk_widget_set_visual(pet,rgba);
        canvas=gtk_drawing_area_new();
        gtk_widget_set_can_focus(canvas,TRUE);
        gtk_widget_set_app_paintable(canvas,TRUE);
        gtk_container_add(GTK_CONTAINER(pet),canvas);
        gtk_widget_add_events(canvas,GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK|GDK_POINTER_MOTION_MASK|
                                    GDK_ENTER_NOTIFY_MASK|GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(canvas,"draw",reinterpret_cast<GCallback>(+[](GtkWidget*,cairo_t* cr,App* a)->gboolean{
            cairodraw::Graphics g(cr);
            g.Clear(cairodraw::Color(0,0,0,0));
            const auto viewport=a->viewport();
            const int hovered=a->inCanvas && !a->dragging && !a->menuOpen && !a->modalOpen
                ? viewport.ingredientAt(a->session.game,a->localX,a->localY) : -1;
            viewport.draw(g,a->session.game,a->session.motion,a->noodles,hovered);return TRUE;
        }),this);
        g_signal_connect(canvas,"button-press-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button==3){a->popup(e);return TRUE;}
            gtk_widget_grab_focus(a->canvas);
            const int id=a->viewport().ingredientAt(a->session.game,e->x,e->y);
            if(e->button==1 && id>=0){if(!a->controls.kitchen.trayMode(a->session.game))a->session.preferIngredient(id);a->refresh();}
            else if(e->button==1 && (e->state&GDK_SHIFT_MASK)){
                a->dragging=true;gtk_window_begin_move_drag(GTK_WINDOW(a->pet),e->button,e->x_root,e->y_root,e->time);
            } else a->controls.mouseButton(mouseBit(e->button),desktop::Focus::play,seconds());
            return TRUE;
        }),this);
        g_signal_connect(canvas,"button-release-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton*,App* a)->gboolean{
            a->dragging=false;a->havePointer=false;return FALSE;
        }),this);
        g_signal_connect(canvas,"enter-notify-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventCrossing* e,App* a)->gboolean{
            a->inCanvas=true;a->localX=e->x;a->localY=e->y;return FALSE;
        }),this);
        g_signal_connect(canvas,"motion-notify-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventMotion* e,App* a)->gboolean{
            if(a->inCanvas && !a->input.x11()) a->delta=a->delta+kitchen::Vec{float(e->x-a->localX),float(e->y-a->localY)};
            a->inCanvas=true;a->localX=e->x;a->localY=e->y;
            if(!(e->state&GDK_BUTTON1_MASK))a->dragging=false;
            return FALSE;
        }),this);
        g_signal_connect(canvas,"leave-notify-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventCrossing*,App* a)->gboolean{
            a->inCanvas=false;a->delta={};return FALSE;
        }),this);
        attachKeys(pet);
        createShop();
        resizePet();
        if(input.x11()){
            GdkDisplay* display=gdk_display_get_default();
            GdkMonitor* monitor=nullptr;
            if(session.game.x!=INT_MIN && session.game.y!=INT_MIN)
                monitor=gdk_display_get_monitor_at_point(display,session.game.x,session.game.y);
            if(!monitor)monitor=gdk_display_get_primary_monitor(display);
            if(!monitor)monitor=gdk_display_get_monitor(display,0);
            if(monitor){
                GdkRectangle r;gdk_monitor_get_workarea(monitor,&r);
                const bool saved=session.game.x>=r.x && session.game.x<r.x+r.width && session.game.y>=r.y && session.game.y<r.y+r.height;
                gtk_window_move(GTK_WINDOW(pet),saved?session.game.x:r.x+r.width-pixelWidth-10,
                               saved?session.game.y:r.y+r.height-pixelHeight-6);
            }
            g_signal_connect(pet,"configure-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventConfigure* e,App* a)->gboolean{
                a->session.setWindowPosition(e->x,e->y);
                return FALSE;
            }),this);
        }
        g_signal_connect(pet,"destroy",reinterpret_cast<GCallback>(+[](GtkWidget*,App* a){
            if(a->timer){g_source_remove(a->timer);a->timer=0;}gtk_main_quit();
        }),this);
        gtk_widget_show_all(pet);gtk_widget_grab_focus(canvas);
        session.startClock(seconds());
        if(session.game.obsMode==kitchen::ObsMode::only){
            // The XEmbed notification is delivered by the GTK main loop.
            restoreObsTimer=g_timeout_add(150,+[](gpointer data)->gboolean{
                auto* app=static_cast<App*>(data);
                app->restoreObsTimer=0;
                app->setObsMode(app->session.game.obsMode,true);
                return G_SOURCE_REMOVE;
            },this);
        }
        createTray();
        if(!restoreObsTimer || trayEmbedded())setObsMode(session.game.obsMode,true);
        timer=g_timeout_add(16,+[](gpointer p)->gboolean{static_cast<App*>(p)->tick();return G_SOURCE_CONTINUE;},this);
    }
};
}

int main(int argc,char** argv) {
    std::vector<std::string> languages;
    for (const auto* tag=g_get_language_names(); *tag; ++tag) languages.emplace_back(*tag);
    i18n::selectLanguages(languages);
    if(!gtk_init_check(&argc,&argv)){std::fputs(msg::graphicalSessionRequired.utf8(),stderr);return 1;}
    gdk_set_program_class("CatsWok");
    try {
        const std::string fontRule=std::string("* { font-family: \"")+cairodraw::embeddedFaces().family()+"\", sans-serif; }";
        auto* css=gtk_css_provider_new();
        gtk_css_provider_load_from_data(css,fontRule.c_str(),-1,nullptr);
        gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),GTK_STYLE_PROVIDER(css),GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        g_object_unref(css);
        App app;
        app.start();
        gtk_main();
        if(!app.session.game.save()){std::fputs(msg::saveFailed.utf8(),stderr);return 1;}
    } catch(const std::exception& e){
        std::fprintf(stderr,"%s: %s\n",msg::appTitle.utf8(),e.what());return 1;
    }
    return 0;
}
