#pragma once
#include "core/messages.h"
#include "core/input_settings.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace keycode {
inline std::wstring label(const TossKey& key) {
    const auto vk = key.vk;
#ifdef _WIN32
    if (vk == VK_PAUSE) return msg::pause.wide();
    if (vk == VK_SNAPSHOT) return msg::printScreen.wide();
    const unsigned scan = key.scan ? key.scan : MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    LONG code = LONG((scan & 255) << 16);
    if ((key.flags & 2) || (scan & 0xff00)) code |= 1 << 24;
    wchar_t text[96]{};
    if (GetKeyNameTextW(code, text, 96) > 0) return text;
#endif
    switch (vk) {
    case space: return msg::space.wide();
    case enter: return msg::enter.wide();
    case left: return msg::leftArrow.wide();
    case up: return msg::upArrow.wide();
    case right: return msg::rightArrow.wide();
    case down: return msg::downArrow.wide();
    case 0x09: return msg::tab.wide();
    case 0x10: return msg::shift.wide();
    case 0x11: return msg::ctrl.wide();
    case 0x12: return msg::alt.wide();
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::wstring(1, wchar_t(vk));
    if (vk >= 0x70 && vk <= 0x87) return msg::functionKey.format(vk - 0x6f);
    return msg::numberedKey.format(vk);
}
}
