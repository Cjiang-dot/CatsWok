#pragma once
#include <string>

namespace ui_font {
struct Face {
    std::wstring name;
    int regular=0,bold=1;
    int style(bool isBold) const {return isBold?bold:regular;}
};
}

#ifndef _WIN32
namespace ui_font {
inline const Face& selected(){static const Face face{L"sans-serif"};return face;}
}
#else
#include "core/messages.h"
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <algorithm>
#include <cwchar>
#include <iterator>
#include <vector>

namespace ui_font {
namespace detail {
inline constexpr const wchar_t* preferred[]={
    L"Segoe UI",L"Microsoft YaHei UI",L"Microsoft YaHei",L"DengXian",L"SimHei",L"SimSun",
    L"Noto Sans CJK SC",L"Source Han Sans SC",L"Microsoft JhengHei",L"PMingLiU",L"Arial Unicode MS"
};
inline std::wstring glyphSample(){
    std::wstring sample=L"0123456789";
    for (auto label : {msg::kitchenTitle,msg::bases,msg::seasonings,msg::ingredients,msg::wardrobe,
                       msg::recipes,msg::appTitle,msg::plainFriedRice,msg::wideRiceNoodles,msg::slicedRiceCakes,
                       msg::scallions,msg::mincedGarlic,msg::oysterSauce,msg::pickledChilies,
                       msg::chineseSausageSlices,msg::shrimp,msg::hairyCrabPieces})sample+=label.wide();
    return sample;
}

inline bool coversText(HDC dc,const wchar_t* name,int style,const std::wstring& sample){
    if(!dc || std::wcslen(name)>=LF_FACESIZE)return false;
    LOGFONTW description{};
    description.lfHeight=-18;
    description.lfCharSet=DEFAULT_CHARSET;
    description.lfWeight=(style&Gdiplus::FontStyleBold)?FW_BOLD:FW_NORMAL;
    description.lfItalic=(style&Gdiplus::FontStyleItalic)!=0;
    std::wcscpy(description.lfFaceName,name);
    HFONT font=CreateFontIndirectW(&description);
    if(!font)return false;
    HGDIOBJ previous=SelectObject(dc,font);
    std::vector<WORD> glyphs(sample.size());
    const DWORD count=GetGlyphIndicesW(dc,sample.c_str(),int(glyphs.size()),glyphs.data(),GGI_MARK_NONEXISTING_GLYPHS);
    SelectObject(dc,previous);DeleteObject(font);
    return count==std::size(glyphs) && std::none_of(std::begin(glyphs),std::end(glyphs),[](WORD glyph){return glyph==0xffff;});
}

struct Probe {
    HDC dc=CreateCompatibleDC(nullptr);
    const std::wstring sample=glyphSample();
    ~Probe(){if(dc)DeleteDC(dc);}
    bool operator()(const wchar_t* name,Face& result) const {
        // GDI silently substitutes missing faces; check the actual GDI+ family first.
        Gdiplus::FontFamily family(name);
        if(family.GetLastStatus()!=Gdiplus::Ok)return false;
        int regular=-1;
        for(int style:{Gdiplus::FontStyleRegular,Gdiplus::FontStyleBold,Gdiplus::FontStyleItalic,Gdiplus::FontStyleBoldItalic})
            if(family.IsStyleAvailable(style) && coversText(dc,name,style,sample)){regular=style;break;}
        if(regular<0)return false;
        const int bold=family.IsStyleAvailable(Gdiplus::FontStyleBold) && coversText(dc,name,Gdiplus::FontStyleBold,sample)
            ?Gdiplus::FontStyleBold:regular;
        result={name,regular,bold};return true;
    }
};

inline int CALLBACK collect(const LOGFONTW* font,const TEXTMETRICW*,DWORD,LPARAM context){
    if(font->lfFaceName[0]==L'@')return 1; // Vertical writing is unsuitable for UI text.
    auto& names=*reinterpret_cast<std::vector<std::wstring>*>(context);
    if(std::none_of(names.begin(),names.end(),[&](const auto& name){return _wcsicmp(name.c_str(),font->lfFaceName)==0;}))
        names.emplace_back(font->lfFaceName);
    return 1;
}
inline std::vector<std::wstring> installed(){
    std::vector<std::wstring> names;
    if(HDC dc=CreateCompatibleDC(nullptr)){
        LOGFONTW filter{};filter.lfCharSet=DEFAULT_CHARSET;
        EnumFontFamiliesExW(dc,&filter,collect,reinterpret_cast<LPARAM>(&names),0);
        DeleteDC(dc);
    }
    return names;
}

template<class Check,class Enumerate>
Face choose(Check&& check,Enumerate&& enumerate,const Face& fallback){
    Face face;
    for(const auto* name:preferred)if(check(name,face))return face;
    for(const auto& name:enumerate())if(check(name.c_str(),face))return face;
    return fallback;
}
inline Face generic(){
    const auto* family=Gdiplus::FontFamily::GenericSansSerif();
    wchar_t name[LF_FACESIZE]{};
    if(family && family->GetFamilyName(name)==Gdiplus::Ok){
        const int regular=family->IsStyleAvailable(Gdiplus::FontStyleRegular)?Gdiplus::FontStyleRegular:Gdiplus::FontStyleBold;
        return {name,regular,family->IsStyleAvailable(Gdiplus::FontStyleBold)?Gdiplus::FontStyleBold:regular};
    }
    return {L"Microsoft Sans Serif"};
}
}

inline const Face& selected(){
    // Store only names/styles, so no GDI+ objects outlive GdiplusShutdown.
    // Discovery runs once at startup, never during scrolling or animation.
    static const Face face=[](){detail::Probe probe;return detail::choose(probe,detail::installed,detail::generic());}();
    return face;
}
}
#endif

namespace ui_font {
inline const wchar_t* name(){return selected().name.c_str();}
inline int style(bool bold){return selected().style(bold);}
}
