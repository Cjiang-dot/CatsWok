#pragma once
#include <gdk/gdkx.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XInput2.h>

// A separate X connection keeps XI2 cookies out of GDK's event queue.
// Wayland clients use only the focused GTK seat events.
class X11Input {
public:
    explicit X11Input(GdkDisplay* display) {
        if (!GDK_IS_X11_DISPLAY(display)) return;
        connection = XOpenDisplay(gdk_display_get_name(display));
        if (!connection) return;

        int event = 0, error = 0, major = 2, minor = 0;
        if (!XQueryExtension(connection, "XInputExtension", &opcode, &event, &error) ||
            XIQueryVersion(connection, &major, &minor) != Success) return;
        unsigned char bits[XIMaskLen(XI_RawButtonRelease)]{};
        XISetMask(bits, XI_RawKeyPress);
        XISetMask(bits, XI_RawKeyRelease);
        XISetMask(bits, XI_RawButtonPress);
        XIEventMask mask{XIAllMasterDevices, int(sizeof(bits)), bits};
        available = XISelectEvents(connection, DefaultRootWindow(connection), &mask, 1) == Success;
        XFlush(connection);
    }
    ~X11Input() { if (connection) XCloseDisplay(connection); }
    X11Input(const X11Input&) = delete;
    X11Input& operator=(const X11Input&) = delete;

    template<class Key, class Button>
    void poll(Key key, Button button) {
        if (!available) return;
        while (XPending(connection)) {
            XEvent event{};
            XNextEvent(connection, &event);
            auto& cookie = event.xcookie;
            if (event.type != GenericEvent || cookie.extension != opcode || !XGetEventData(connection, &cookie)) continue;
            auto* raw = static_cast<XIRawEvent*>(cookie.data);
            switch (cookie.evtype) {
            case XI_RawKeyPress: case XI_RawKeyRelease:
                if (!(raw->flags & XIKeyRepeat))
                    key(raw->deviceid, raw->detail, XkbKeycodeToKeysym(connection, raw->detail, 0, 0), cookie.evtype == XI_RawKeyPress);
                break;
            case XI_RawButtonPress: button(raw->detail); break;
            }
            XFreeEventData(connection, &cookie);
        }
    }

    bool pointer(GtkWidget* pet, int originX, int originY, int& rootX, int& rootY, int& x, int& y) const {
        if (!connection) return false;
        auto* seat = gdk_display_get_default_seat(gtk_widget_get_display(pet));
        auto* pointer = seat ? gdk_seat_get_pointer(seat) : nullptr;
        if (!pointer) return false;
        // GTK reports both the pointer and the window origin in logical pixels.
        gdk_device_get_position(pointer, nullptr, &rootX, &rootY);
        if (gtk_widget_get_mapped(pet))
            gdk_window_get_origin(gtk_widget_get_window(pet), &originX, &originY);
        if (originX == INT_MIN || originY == INT_MIN) return false;
        x = rootX - originX;
        y = rootY - originY;
        return true;
    }
    bool x11() const { return connection != nullptr; }
private:
    Display* connection = nullptr;
    int opcode = 0;
    bool available = false;
};
