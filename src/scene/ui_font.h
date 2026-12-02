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
#include "core/embedded_fonts.h"
#include <cstring>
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

// Use the private GDI+ collection for custom painting and register the same
// face with GDI for native edit controls. Neither registration installs a font.
class EmbeddedFace {
    Gdiplus::PrivateFontCollection collection_;
    std::wstring name_;
    HANDLE handle_=nullptr;
    std::vector<WCRANGE> ranges_;
public:
    explicit EmbeddedFace(embedded_fonts::Bytes bytes) {
        DWORD count=0;
        handle_=AddFontMemResourceEx(const_cast<unsigned char*>(bytes.data),DWORD(bytes.size),nullptr,&count);
        if(!handle_ || collection_.AddMemoryFont(bytes.data,INT(bytes.size))!=Gdiplus::Ok)return;
        Gdiplus::FontFamily family;
        INT found=0;
        wchar_t name[LF_FACESIZE]{};
        if(collection_.GetFamilies(1,&family,&found)!=Gdiplus::Ok || found!=1 ||
           family.GetFamilyName(name)!=Gdiplus::Ok || !family.IsStyleAvailable(Gdiplus::FontStyleRegular))return;
        if(HDC dc=CreateCompatibleDC(nullptr)){
            HFONT font=CreateFontW(-18,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                                   OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,DEFAULT_QUALITY,DEFAULT_PITCH,name);
            if(font){
                HGDIOBJ old=SelectObject(dc,font);
                wchar_t actual[LF_FACESIZE]{};
                if(old && old!=HGDI_ERROR && GetTextFaceW(dc,LF_FACESIZE,actual)>0 && _wcsicmp(actual,name)==0){
                    const auto n=GetFontUnicodeRanges(dc,nullptr);
                    if(n){
                        std::vector<DWORD> storage((n+sizeof(DWORD)-1)/sizeof(DWORD));
                        auto* glyphs=reinterpret_cast<GLYPHSET*>(storage.data());
                        if(GetFontUnicodeRanges(dc,glyphs)){
                            ranges_.assign(glyphs->ranges,glyphs->ranges+glyphs->cRanges);
                            name_=name;
                        }
                    }
                }
                if(old && old!=HGDI_ERROR)SelectObject(dc,old);
                DeleteObject(font);
            }
            DeleteDC(dc);
        }
    }
    ~EmbeddedFace(){if(handle_)RemoveFontMemResourceEx(handle_);}
    EmbeddedFace(const EmbeddedFace&)=delete;
    EmbeddedFace& operator=(const EmbeddedFace&)=delete;
    bool covers(std::wstring_view text) const {
        if(name_.empty())return false;
        for(const auto ch:text){
            if(ch==L'\n' || ch==L'\r' || ch==L'\t')continue;
            const auto next=std::upper_bound(ranges_.begin(),ranges_.end(),ch,
                [](wchar_t c,const WCRANGE& range){return c<range.wcLow;});
            if(next==ranges_.begin())return false;
            const auto& range=*std::prev(next);
            if(unsigned(ch)-unsigned(range.wcLow)>=range.cGlyphs)return false;
        }
        return true;
    }
    const wchar_t* name() const {return name_.c_str();}
    const Gdiplus::PrivateFontCollection* collection() const {return &collection_;}
};

class EmbeddedSet;
inline const EmbeddedSet* activeEmbedded=nullptr;
class EmbeddedSet {
    EmbeddedFace face_{embedded_fonts::sourceHanSans};
public:
    EmbeddedSet(){activeEmbedded=this;}
    ~EmbeddedSet(){activeEmbedded=nullptr;}
    EmbeddedSet(const EmbeddedSet&)=delete;
    EmbeddedSet& operator=(const EmbeddedSet&)=delete;
    const EmbeddedFace* forText(std::wstring_view text) const {
        return face_.covers(text)?&face_:nullptr;
    }
};
inline const EmbeddedFace* embeddedFor(std::wstring_view text){
    return activeEmbedded?activeEmbedded->forText(text):nullptr;
}
inline const wchar_t* nativeName(std::wstring_view text){
    if(const auto* custom=embeddedFor(text))return custom->name();
    return selected().name.c_str();
}

}
#endif

namespace ui_font {
inline const wchar_t* name(){return selected().name.c_str();}
inline int style(bool bold){return selected().style(bold);}
}
