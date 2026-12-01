#pragma once
#include "core/input_settings.h"
#ifdef _WIN32
#include <windows.h>
#endif

namespace keycode {
inline std::wstring label(const TossKey& key) {
    const auto vk = key.vk;
#ifdef _WIN32
    if (vk == VK_PAUSE) return L"Pause";
    if (vk == VK_SNAPSHOT) return L"Print Screen";
    const unsigned scan = key.scan ? key.scan : MapVirtualKeyW(vk, MAPVK_VK_TO_VSC_EX);
    LONG code = LONG((scan & 255) << 16);
    if ((key.flags & 2) || (scan & 0xff00)) code |= 1 << 24;
    wchar_t text[96]{};
    if (GetKeyNameTextW(code, text, 96) > 0) return text;
#endif
    switch (vk) {
    case space: return L"Space";
    case enter: return L"Enter";
    case left: return L"←";
    case up: return L"↑";
    case right: return L"→";
    case down: return L"↓";
    case 0x09: return L"Tab";
    case 0x10: return L"Shift";
    case 0x11: return L"Ctrl";
    case 0x12: return L"Alt";
    }
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) return std::wstring(1, wchar_t(vk));
    if (vk >= 0x70 && vk <= 0x87) return L"F" + std::to_wstring(vk - 0x6f);
    return L"键 " + std::to_wstring(vk);
}
}
