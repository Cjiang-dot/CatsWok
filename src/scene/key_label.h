#pragma once
#include "core/input_settings.h"
#ifdef _WIN32
#include <windows.h>
#endif

inline std::wstring TossKey::label() const {
#ifdef _WIN32
        if(vk==VK_PAUSE)return L"Pause";
        if(vk==VK_SNAPSHOT)return L"Print Screen";
        unsigned make=scan?scan:MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX);
        LONG code=LONG((make&255)<<16);if((flags&2) || (make&0xFF00))code|=1<<24;
        wchar_t text[96]{};
        if(GetKeyNameTextW(code,text,96)>0)return text;
#endif
        if (vk == keycode::space) return L"Space";
        if (vk == keycode::enter) return L"Enter";
        if (vk >= 'A' && vk <= 'Z') return std::wstring(1, wchar_t(vk));
        if (vk >= '0' && vk <= '9') return std::wstring(1, wchar_t(vk));
        if (vk >= 0x70 && vk <= 0x87) return L"F" + std::to_wstring(vk - 0x6f);
        return L"键 "+std::to_wstring(vk);
    }
