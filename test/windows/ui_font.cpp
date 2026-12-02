#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "scene/drawing.h"
#include <cstdio>
#include <cstdlib>

void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}

void render(const ui_font::Face& face){
    Gdiplus::FontFamily family(face.name.c_str());
    require(family.GetLastStatus()==Gdiplus::Ok,"Selected font family cannot be opened");
    for(bool bold:{false,true}){
        Gdiplus::Font font(&family,18,face.style(bold),Gdiplus::UnitPixel);
        require(font.GetLastStatus()==Gdiplus::Ok,"Fallback font style cannot be created");
        Gdiplus::Bitmap bitmap(880,36,PixelFormat32bppARGB);
        Gdiplus::Graphics graphics(&bitmap);graphics.Clear(Gdiplus::Color::White);
        Gdiplus::SolidBrush brush(Gdiplus::Color::Black);
        require(graphics.DrawString(ui_font::detail::glyphSample().c_str(),-1,&font,Gdiplus::PointF(0,0),&brush)==Gdiplus::Ok,
            "Fallback cannot draw Chinese UI text");
        graphics.Flush(Gdiplus::FlushIntentionSync);
        int ink=0;
        for(int y=0;y<36;++y)for(int x=0;x<880;++x){Gdiplus::Color pixel;bitmap.GetPixel(x,y,&pixel);ink+=pixel.GetRed()<200;}
        require(ink>800,"Fallback rendering is empty");
    }
}

int main(){
    i18n::selectLanguages({"zh-CN"});
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
    require(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        ui_font::detail::Probe probe;
        ui_font::Face face;
        require(!probe(L"CatKitchen-deliberately-missing",face),"Missing family accepted through silent GDI substitution");
        require(!probe(L"Arial",face),"Latin-only font accepted for Chinese UI");
        render(ui_font::selected());
        const auto* cached=&ui_font::selected();
        require(cached==&ui_font::selected(),"Font discovery is not cached");

        int enumerations=0;
        auto enumerate=[&](){++enumerations;return ui_font::detail::installed();};
        auto withoutUi=[&](const wchar_t* name,ui_font::Face& result){
            return std::wcscmp(name,L"Microsoft YaHei UI")!=0 && probe(name,result);
        };
        auto win7=ui_font::detail::choose(withoutUi,enumerate,ui_font::detail::generic());
        require(win7.name!=L"Microsoft YaHei UI","Missing UI font was not bypassed");
        require(probe(win7.name.c_str(),face),"Missing UI font did not fall back to installed Chinese font");
        render(win7);
        if(probe(L"Microsoft YaHei",face)){
            require(win7.name==L"Microsoft YaHei","Windows 7 YaHei fallback was skipped");
            require(enumerations==0,"Common fallback unnecessarily enumerated every font");
        }

        auto withoutYahei=[&](const wchar_t* name,ui_font::Face& result){
            return std::wstring(name).find(L"YaHei")==std::wstring::npos && probe(name,result);
        };
        const auto older=ui_font::detail::choose(withoutYahei,enumerate,ui_font::detail::generic());
        require(probe(older.name.c_str(),face),"Missing YaHei families did not select another Chinese font");
        render(older);
        if(probe(L"SimSun",face))render(face); // Verify the older regular/bold font path as well.

        // Exercise the discovery branch for a Chinese face outside the preference list.
        bool found=false;
        for(const auto& name:ui_font::detail::installed()){
            bool preferred=false;for(const auto* known:ui_font::detail::preferred)preferred|=_wcsicmp(name.c_str(),known)==0;
            if(preferred || !probe(name.c_str(),face))continue;
            const auto extra=ui_font::detail::choose(
                [&](const wchar_t* candidate,ui_font::Face& result){return name==candidate && probe(candidate,result);},
                enumerate,ui_font::detail::generic());
            require(extra.name==name,"Installed Chinese font outside preferred list was not discovered");
            render(extra);found=true;break;
        }
        require(found,"No nonpreferred Chinese font available to exercise enumeration");

        const ui_font::Face fallback{L"Last resort",0,0};
        const auto last=ui_font::detail::choose([](const wchar_t*,ui_font::Face&){return false;},
            [](){return std::vector<std::wstring>{};},fallback);
        require(last.name==fallback.name && last.style(true)==0,"Empty font list has no safe final fallback");
        std::wprintf(L"Font fallback passed: normal=%ls, missing UI=%ls, missing YaHei=%ls.\n",
            ui_font::name(),win7.name.c_str(),older.name.c_str());

        const ui_font::EmbeddedSet embedded;
        const auto* latin=ui_font::embeddedFor(L"Kitchen 42");
        const auto* chinese=ui_font::embeddedFor(L"\u6599\u7406 42");
        require(latin && chinese==latin && std::wcscmp(latin->name(),L"Source Han Sans CN")==0,"Source Han Sans must cover both Latin and Chinese");
        require(!ui_font::embeddedFor(L"\U0001f408"),"Missing embedded glyph must fall back");

        for(const auto* text:{L"Kitchen 42",L"\u6599\u7406 42"}){
            ui_font::TextFont custom(text,22,true);
            require(custom.face && custom.family.GetLastStatus()==Gdiplus::Ok &&
                    custom.font.GetLastStatus()==Gdiplus::Ok,"Custom drawing font could not be created");
            Gdiplus::Bitmap bitmap(140,40,PixelFormat32bppARGB);
            Gdiplus::Graphics graphics(&bitmap);
            graphics.Clear(Gdiplus::Color::White);
            Gdiplus::SolidBrush brush(Gdiplus::Color::Black);
            Gdiplus::RectF bounds;
            require(graphics.MeasureString(text,-1,&custom.font,Gdiplus::PointF(0,0),&bounds)==Gdiplus::Ok &&
                    bounds.Width>20,"Custom font did not measure");
            require(graphics.DrawString(text,-1,&custom.font,Gdiplus::PointF(0,0),&brush)==Gdiplus::Ok,
                    "Custom font did not draw");
            graphics.Flush(Gdiplus::FlushIntentionSync);
            int ink=0;
            for(int y=0;y<40;++y)for(int x=0;x<140;++x){
                Gdiplus::Color pixel;bitmap.GetPixel(x,y,&pixel);ink+=pixel.GetRed()<200;
            }
            require(ink>50,"Custom font rendering is empty");
        }
        std::wprintf(L"Embedded Source Han Sans passed: %ls.\n",latin->name());
    }
    Gdiplus::GdiplusShutdown(token);
}
