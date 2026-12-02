#pragma once
#ifdef _WIN32
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
namespace drawing = Gdiplus;
#elif defined(__APPLE__)
#include "platform/macos/graphics.h"
namespace drawing = macdraw;
#else
#include "platform/ubuntu/graphics.h"
namespace drawing = cairodraw;
#endif
#include "ui_font.h"


namespace ui_font {
struct TextFont {
#ifdef _WIN32
    const EmbeddedFace* face;
#endif
    drawing::FontFamily family;
    drawing::Font font;
    TextFont(std::wstring_view text,float size,bool bold)
#ifdef _WIN32
        :face(embeddedFor(text)),family(face?face->name():name(),face?face->collection():nullptr),
         font(&family,size,face?Gdiplus::FontStyleRegular:style(bold),drawing::UnitPixel){}
#else
        :family(name()),font(&family,size,style(bold),drawing::UnitPixel,text){}
#endif
};
}
