#include "platform/posix/player_files.h"
#include "scene/desktop_controls.h"
#include <gtk/gtk.h>
#include "x11_input.h"
#include <cstdio>
#include <set>

namespace {

double seconds() { return g_get_monotonic_time() / 1.e6; }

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
    desktop::PlayerFiles files{g_get_user_data_dir()};
    kitchen::Session session{files.save};
    desktop::Controls controls{session};
    X11Input input{gdk_display_get_default()};
    art::NoodleVisuals noodles;
    art::SceneLayout scene=art::sceneLayout(session.game);
    GtkWidget *pet=nullptr, *canvas=nullptr, *shop=nullptr, *page=nullptr, *search=nullptr, *menu=nullptr;
    guint timer=0;
    int pixelWidth=0, pixelHeight=0;
    bool menuOpen=false, modalOpen=false, havePointer=false, inCanvas=false, dragging=false;
    double lastX=0, lastY=0, localX=0, localY=0;
    kitchen::Vec delta{};
    std::set<std::pair<int,unsigned>> pressed;

    int width() const { return gtk_widget_get_allocated_width(page); }
    int height() const { return gtk_widget_get_allocated_height(page); }
    bool shopVisible() const { return gtk_widget_get_visible(shop); }
    bool localFocus() const {
        return gtk_window_is_active(GTK_WINDOW(pet)) || gtk_window_has_toplevel_focus(GTK_WINDOW(pet)) ||
            (shopVisible() && (gtk_window_is_active(GTK_WINDOW(shop)) || gtk_window_has_toplevel_focus(GTK_WINDOW(shop))));
    }
    bool overWindow(GtkWidget* widget,int x,int y) const {
        if (!gtk_widget_get_mapped(widget)) return false;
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
    }
    void openShop() {
        controls.cancelInput();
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
        const bool sampled=input.pointer(pet,rootX,rootY,x,y);
        const bool overShop=sampled && overWindow(shop,rootX,rootY);
        input.poll([&](int device,unsigned raw,guint sym,bool down) {
            const unsigned code=binding(sym);
            const auto id=std::make_pair(device,raw);
            if (!down) {pressed.erase(id);controls.release(code);return;}
            if (!localFocus() && !menuOpen && !modalOpen && pressed.insert(id).second)
                controls.press(code,desktop::Focus::play,seconds(),0);
        },[&](unsigned button) {
            if (!menuOpen && !modalOpen && !overShop && !overWindow(pet,rootX,rootY) &&
                (session.game.controls.mouseAdd & mouseBit(button))) session.season(seconds());
        });
        kitchen::FrameInput frame;
        if (sampled) {
            if (havePointer) delta={float(rootX-lastX),float(rootY-lastY)};
            lastX=rootX; lastY=rootY; havePointer=true; localX=x; localY=y;
        }
        const float scale=session.game.scale/100.f;
        if(sampled || inCanvas)
            frame.gazeFromEyes=kitchen::Vec{float(localX/scale-scene.offsetX-art::faceX),float(localY/scale-art::eyeY)};
        if(!menuOpen && !modalOpen && !overShop && !dragging) frame.pointerDelta=delta;
        frame.tossKeyHeld=controls.heldToss && !menuOpen && !modalOpen;
        delta={};
        const double t=seconds();
        if(session.step(t,frame) && shopVisible()) refresh();
        const double age=t-session.motion.lastBox;
        scene=art::sceneLayout(session.game,age>=0 && age<6);
        resizePet();
        gtk_widget_queue_draw(canvas);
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
        if(inShop && code==keycode::escape && !controls.kitchen.capturingKey) {gtk_widget_hide(shop);controls.cancelInput();return true;}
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
        shop=gtk_window_new(GTK_WINDOW_TOPLEVEL); gtk_window_set_title(GTK_WINDOW(shop),"后厨");
        gtk_window_set_default_size(GTK_WINDOW(shop),820,650);
        GtkWidget* overlay=gtk_overlay_new();
        gtk_container_add(GTK_CONTAINER(shop),overlay);
        page=gtk_drawing_area_new(); gtk_widget_set_size_request(page,750,500);
        gtk_widget_set_can_focus(page,TRUE);
        gtk_container_add(GTK_CONTAINER(overlay),page);
        search=gtk_search_entry_new();
        gtk_entry_set_placeholder_text(GTK_ENTRY(search),"搜索食材");
        gtk_widget_set_halign(search,GTK_ALIGN_START);gtk_widget_set_valign(search,GTK_ALIGN_START);
        gtk_overlay_add_overlay(GTK_OVERLAY(overlay),search);
        gtk_widget_show_all(overlay);
        gtk_widget_add_events(page,GDK_BUTTON_PRESS_MASK|GDK_SCROLL_MASK|GDK_SMOOTH_SCROLL_MASK);
        g_signal_connect(page,"draw",reinterpret_cast<GCallback>(+[](GtkWidget*,cairo_t* cr,App* a)->gboolean{
            cairodraw::Graphics g(cr);a->controls.kitchen.paint(g,a->session.game,a->width(),a->height());return TRUE;
        }),this);
        g_signal_connect(page,"size-allocate",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkRectangle*,App* a){a->refresh();}),this);
        g_signal_connect(page,"button-press-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button!=1)return FALSE;
            gtk_widget_grab_focus(a->page);a->controls.click(e->x,e->y,a->width(),a->height());a->refresh();return TRUE;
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
        g_signal_connect(shop,"hide",reinterpret_cast<GCallback>(+[](GtkWidget*,App* a){a->controls.cancelInput();}),this);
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
    void popup(GdkEventButton* event) {
        if(menu)gtk_widget_destroy(menu);
        menu=gtk_menu_new();
        addItem("后厨",+[](GtkMenuItem*,App* a){a->openShop();});
        addItem(session.game.paused?"继续炒饭":"暂停炒饭",+[](GtkMenuItem*,App* a){
            a->session.game.paused=!a->session.game.paused;a->session.game.dirty=true;a->controls.changed();
        });
        GtkWidget* sizes=gtk_menu_new();
        GtkWidget* scaleItem=gtk_menu_item_new_with_label("缩放");
        gtk_menu_item_set_submenu(GTK_MENU_ITEM(scaleItem),sizes);gtk_menu_shell_append(GTK_MENU_SHELL(menu),scaleItem);
        for(int n:{65,80,100,120,140}){
            GtkWidget* item=gtk_menu_item_new_with_label((std::to_string(n)+"%").c_str());
            g_object_set_data(G_OBJECT(item),"scale",GINT_TO_POINTER(n));
            gtk_menu_shell_append(GTK_MENU_SHELL(sizes),item);
            g_signal_connect(item,"activate",reinterpret_cast<GCallback>(+[](GtkMenuItem* it,App* a){
                a->session.game.scale=GPOINTER_TO_INT(g_object_get_data(G_OBJECT(it),"scale"));
                a->session.game.dirty=true;a->controls.changed();a->resizePet();
            }),this);
        }
        addItem("重新开始…",+[](GtkMenuItem*,App* a){
            auto* confirm=gtk_message_dialog_new(GTK_WINDOW(a->pet),GTK_DIALOG_MODAL,GTK_MESSAGE_QUESTION,
                GTK_BUTTONS_NONE,"%s","重新开始并清空金币、已购物品、图鉴和当前锅？");
            gtk_dialog_add_buttons(GTK_DIALOG(confirm),"取消",GTK_RESPONSE_CANCEL,"重新开始",GTK_RESPONSE_ACCEPT,nullptr);
            gtk_dialog_set_default_response(GTK_DIALOG(confirm),GTK_RESPONSE_CANCEL);
            if(a->runDialog(confirm)!=GTK_RESPONSE_ACCEPT)return;
            if(!a->session.restart(seconds())){
                auto* error=gtk_message_dialog_new(GTK_WINDOW(a->pet),GTK_DIALOG_MODAL,GTK_MESSAGE_ERROR,
                    GTK_BUTTONS_CLOSE,"%s","存档写入失败，进度已保留。");
                a->runDialog(error);return;
            }
            a->controls.cancelInput();a->controls.kitchen={};a->noodles={};a->refresh();
        });
        addItem("开源许可",+[](GtkMenuItem*,App* a){
            auto* dialog=gtk_message_dialog_new(GTK_WINDOW(a->pet),GTK_DIALOG_MODAL,GTK_MESSAGE_INFO,GTK_BUTTONS_CLOSE,
                                                 "%s",cairodraw::utf8(kitchen::kurocatNotice).c_str());
            a->runDialog(dialog);
        });
        addItem("退出",+[](GtkMenuItem*,App* a){gtk_widget_destroy(a->pet);});
        g_signal_connect(menu,"deactivate",reinterpret_cast<GCallback>(+[](GtkMenuShell*,App* a){a->menuOpen=false;a->havePointer=false;}),this);
        controls.cancelInput();menuOpen=true;
        gtk_widget_show_all(menu);gtk_menu_popup_at_pointer(GTK_MENU(menu),reinterpret_cast<GdkEvent*>(event));
    }
    void start() {
        pet=gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_title(GTK_WINDOW(pet),"猫猫炒炒炒");
        gtk_window_set_decorated(GTK_WINDOW(pet),FALSE);
        gtk_window_set_keep_above(GTK_WINDOW(pet),TRUE);
        gtk_widget_set_app_paintable(pet,TRUE);
        GdkScreen* screen=gtk_widget_get_screen(pet);
        if (auto* rgba=gdk_screen_get_rgba_visual(screen)) gtk_widget_set_visual(pet,rgba);
        canvas=gtk_drawing_area_new();
        gtk_widget_set_can_focus(canvas,TRUE);
        gtk_widget_set_app_paintable(canvas,TRUE);
        gtk_container_add(GTK_CONTAINER(pet),canvas);
        gtk_widget_add_events(canvas,GDK_BUTTON_PRESS_MASK|GDK_BUTTON_RELEASE_MASK|GDK_POINTER_MOTION_MASK|GDK_LEAVE_NOTIFY_MASK);
        g_signal_connect(canvas,"draw",reinterpret_cast<GCallback>(+[](GtkWidget*,cairo_t* cr,App* a)->gboolean{
            cairodraw::Graphics g(cr);
            g.Clear(cairodraw::Color(0,0,0,0));
            const float scale=a->session.game.scale/100.f;
            g.ScaleTransform(scale,scale);g.TranslateTransform(a->scene.offsetX,0);
            art::draw(g,a->session.game,a->session.motion,&a->noodles);return TRUE;
        }),this);
        g_signal_connect(canvas,"button-press-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton* e,App* a)->gboolean{
            if(e->button==3){a->popup(e);return TRUE;}
            gtk_widget_grab_focus(a->canvas);
            const float scale=a->session.game.scale/100.f;
            const int id=art::hitTray(a->session.game,e->x/scale-a->scene.offsetX,e->y/scale);
            if(e->button==1 && id>=0){a->session.game.prefer(id);a->controls.changed();a->refresh();}
            else if(e->button==1 && (e->state&GDK_SHIFT_MASK)){
                a->dragging=true;gtk_window_begin_move_drag(GTK_WINDOW(a->pet),e->button,e->x_root,e->y_root,e->time);
            } else if(a->session.game.controls.mouseAdd & mouseBit(e->button)) a->session.season(seconds());
            return TRUE;
        }),this);
        g_signal_connect(canvas,"button-release-event",reinterpret_cast<GCallback>(+[](GtkWidget*,GdkEventButton*,App* a)->gboolean{
            a->dragging=false;a->havePointer=false;return FALSE;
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
                auto& game=a->session.game;
                if(game.x!=e->x || game.y!=e->y){game.x=e->x;game.y=e->y;game.dirty=true;}
                return FALSE;
            }),this);
        }
        g_signal_connect(pet,"destroy",reinterpret_cast<GCallback>(+[](GtkWidget*,App* a){
            if(a->timer){g_source_remove(a->timer);a->timer=0;}gtk_main_quit();
        }),this);
        gtk_widget_show_all(pet);gtk_widget_grab_focus(canvas);
        session.startClock(seconds());
        timer=g_timeout_add(16,+[](gpointer p)->gboolean{static_cast<App*>(p)->tick();return G_SOURCE_CONTINUE;},this);
    }
};
}

int main(int argc,char** argv) {
    if(!gtk_init_check(&argc,&argv)){std::fputs("CatsWok requires a graphical desktop session.\n",stderr);return 1;}
    try {
        App app;
        app.start();
        gtk_main();
        if(!app.session.game.save()){std::fputs("Could not save CatsWok progress.\n",stderr);return 1;}
    } catch(const std::exception& e){
        std::fprintf(stderr,"CatsWok: %s\n",e.what());return 1;
    }
    return 0;
}
