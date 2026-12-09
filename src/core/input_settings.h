#pragma once
#include <algorithm>
#include <string>

// Stable values in the save format, shared by native key adapters.
namespace keycode {
inline constexpr unsigned enter=0x0d, escape=0x1b, space=0x20;
inline constexpr unsigned left=0x25, up=0x26, right=0x27, down=0x28;
}

enum class TossControl {mouse,keyboard,both};
enum class MouseGesture {uniform,slowFast};
inline constexpr int biasRates[]={20,40,80,90};
// How often a pot that fits both the stir-fry and hot soup stalls is drawn into the soup stall.
inline constexpr int soupRates[]={35,50,65,80};
inline constexpr unsigned biasColors[]={0x739A69,0x648FB9,0xD5AE45,0xC96959};
inline int biasIndex(int rate){for(int n=0;n<4;++n)if(biasRates[n]==rate)return n;return 2;}
inline unsigned biasColor(int rate){return biasColors[biasIndex(rate)];}
struct TossKey {
    unsigned vk=0x20,scan=0,flags=0;
    bool matches(unsigned key,unsigned make,unsigned rawFlags) const {
        if(scan && make)return scan==make && (flags&6)==(rawFlags&6);
        return key==vk;
    }
};
struct InputSettings {
    TossControl toss=TossControl::mouse;
    bool usesMouse() const {return toss!=TossControl::keyboard;}
    bool usesKeyboard() const {return toss!=TossControl::mouse;}
    TossKey key;
    unsigned mouseAdd=0; // Left=1, right=2, middle=4.
    MouseGesture gesture=MouseGesture::slowFast;
};
