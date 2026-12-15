#pragma once
#include "scene/kitchen_ui.h"
#include <cstdint>
#include <cmath>

namespace backkitchen {
struct Raster {
    HDC dc=CreateCompatibleDC(nullptr);
    HBITMAP bitmap=nullptr;
    HGDIOBJ previous=nullptr;
    void* pixels=nullptr;
    int width=0,height=0;
    Raster()=default;
    Raster(const Raster&)=delete;
    Raster& operator=(const Raster&)=delete;
    ~Raster(){clear();if(dc)DeleteDC(dc);}
    void clear(){
        if(bitmap){SelectObject(dc,previous);DeleteObject(bitmap);}
        bitmap=nullptr;previous=nullptr;pixels=nullptr;width=height=0;
    }
    bool resize(int w,int h){
        if(bitmap && width==w && height==h)return true;
        if(!dc || w<=0 || h<=0)return false;
        clear();
        BITMAPINFO info{};info.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth=w;info.bmiHeader.biHeight=-h;info.bmiHeader.biPlanes=1;
        info.bmiHeader.biBitCount=32;info.bmiHeader.biCompression=BI_RGB;
        bitmap=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
        if(!bitmap)return false;
        previous=SelectObject(dc,bitmap);width=w;height=h;return true;
    }
};
struct ScrollAnimation {
    double position=0,target=0;
    void jump(double value){position=target=value;}
    void constrain(double maximum){
        position=std::clamp(position,0.0,maximum);target=std::clamp(target,0.0,maximum);
    }
    void add(double amount,double maximum){target=std::clamp(target+amount,0.0,maximum);}
    bool active() const{return std::abs(target-position)>.00001;}
    bool step(double dt){
        const double before=position;
        position+=(target-position)*(1-std::exp(-28*std::clamp(dt,0.0,.05)));
        if(std::abs(target-position)<.025)position=target;
        return before!=position;
    }
};
struct AnimationClock {
    using Period=UINT(WINAPI*)(UINT);
    HMODULE module=nullptr;
    Period beginPeriod=nullptr,endPeriod=nullptr;
    bool enabled=false;
    void begin(){
        if(enabled)return;
        if(!module){
            module=LoadLibraryExW(L"winmm.dll",nullptr,0x00000800);
            if(module){
                beginPeriod=reinterpret_cast<Period>(GetProcAddress(module,"timeBeginPeriod"));
                endPeriod=reinterpret_cast<Period>(GetProcAddress(module,"timeEndPeriod"));
            }
        }
        if(beginPeriod && endPeriod)enabled=beginPeriod(1)==0;
    }
    void end(){if(enabled){endPeriod(1);enabled=false;}}
    ~AnimationClock(){end();if(module)FreeLibrary(module);}
};
struct PageCache {
    Raster page;
    Raster frame;   // offscreen composite target so overlay primitives never show half-drawn
    std::uint64_t key=0;
    bool ready=false;
    int footerSource=0;
    unsigned builds=0;
    void clear(){page.clear();ready=false;}
    static std::uint64_t fingerprint(const UI& ui,const Game& game,int width,int height,float scale){
        std::uint64_t hash=1469598103934665603ULL;
        auto mix=[&](std::uint64_t value){hash^=value;hash*=1099511628211ULL;};
        mix(width);mix(height);mix(std::uint64_t(std::lround(scale*1024)));
        mix(game.kitchenTab);mix(ui.wardrobe);mix(ui.foodGroup+1);mix(ui.packIndex);mix(ui.detailPage);mix(game.trayPage);mix(reinterpret_cast<uintptr_t>(game.registry.get()));
        mix(game.coins);mix(game.favorite+1);
        for(auto h:game.inventory.resolved)mix(h);
        for(bool value:game.inventory.owned)mix(value);
        for(bool value:game.inventory.shown)mix(value);
        for(int i:game.selectedStaples.items)mix(i);
        mix(int(game.stapleMode));for(int i:game.potStaples.items)mix(i);
        mix(game.stallPage);mix(game.focusedStall+1);mix(game.claimedStallRewards);
        mix(game.soupChance);mix(game.alternateSoup);mix(game.ownsSaucepan());mix(int(std::lround(game.soupRemaining*10)));
        mix(game.preferredSlot+1);mix(game.biasChance);mix(ui.settingsPage);
        mix(ui.trayBatch);mix(ui.selectedTrays.size());mix(ui.dragTray+1);
        // Only the set of live trays belongs to the cached page. Their animation frame and
        // sub-cell drag offset are painted on the overlay, so they must not rebuild the page.
        for(const auto& entry:ui.traySettles)
            if(!ui.trayIsDragged(entry.first))mix(entry.first+1);
        mix(0);
        for(int id:ui.selectedTrays)mix(id);
        for(const auto& id:ui.traySelection){mix(id.size());for(unsigned char c:id)mix(c);}
        for(const auto& [id,p]:game.inventory.trayPositions){
            mix(id.size());for(unsigned char c:id)mix(c);
            mix(p.gx);mix(p.gy);mix(p.layer);mix(p.flipped);
        }
        mix(int(game.controls.toss));mix(game.controls.key.vk);mix(game.controls.key.scan);mix(game.controls.key.flags);
        mix(game.controls.mouseAdd);mix(int(game.controls.gesture));mix(ui.capturingKey);
        for(int n:game.dishServings)mix(n);
        for(auto& b:game.dishStaples)for(int n:b.items)mix(n);
        for(const auto& entry:game.dishFirst)for(int n:entry)mix(n);
        for(wchar_t c:ui.note)mix(c);
        mix(ui.foodSearch.size());for(wchar_t c:ui.foodSearch)mix(c);
        // Scroll and keyboard focus do not change the cached content.
        return hash;
    }
    bool draw(HDC target,const UI& ui,const Game& game,int width,int height,float scale,double scroll){
        if(width<=0 || height<=0)return false;
        const int logicalWidth=int(std::lround(width/scale)),logicalHeight=int(std::lround(height/scale));
        const auto current=fingerprint(ui,game,width,height,scale);
        // The cookbook scrolls a canvas taller than the window, so its cached page has to be
        // painted at the full content height rather than at the card-list height.
        const bool album=game.kitchenTab==4;
        if(!ready || current!=key){
            auto view=ui;view.scroll=0;view.focus=-1;
            int fullHeight=logicalHeight;
            if(album)fullHeight=std::max(logicalHeight,int(UI::stallContentHeight(game.stallPage))+48);
            else if(game.kitchenTab!=5){
                const int rows=(int(view.entries(game).size())+1)/2;
                fullHeight=std::max(logicalHeight,int(view.top(game)+rows*view.rowHeight(game)+48));
            }
            const int pixelsHeight=std::max(height,int(std::ceil(fullHeight*scale)))+2;
            if(!page.resize(width,pixelsHeight))return false;
            {
                Gdiplus::Bitmap image(width,pixelsHeight,width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(page.pixels));
                Gdiplus::Graphics graph(&image);graph.ScaleTransform(scale,scale);
                view.paint(graph,game,logicalWidth,fullHeight,true);
                graph.Flush(Gdiplus::FlushIntentionSync);
                if(graph.GetLastStatus()!=Gdiplus::Ok){ready=false;return false;}
            }
            footerSource=int(std::lround((fullHeight-48)*scale));
            ready=true;key=current;++builds;
        }
        const int top=std::clamp(int(std::lround((ui.top(game)-1)*scale)),0,height);
        const int footer=std::clamp(int(std::lround((logicalHeight-48)*scale)),top,height);
        const int body=footer-top;
        const int offset=std::clamp(int(std::lround(scroll*scale)),0,std::max(0,footerSource-top-body));
        // Draw the live tray layer and focus border into an offscreen frame, then present the
        // finished frame in one blit. Painting these directly on the window HDC exposes each
        // GDI+ primitive as it is drawn, so a dragged tray briefly shows its top face without
        // its side walls - the flat-box flicker seen while dragging. The extra frame is only
        // allocated while there is something live to composite.
        const bool live=ui.trayEditor(game) && (ui.dragTray>=0 || !ui.traySettles.empty());
        bool focus=false;Gdiplus::RectF focusRect{};
        if(ui.focus>=0 && ui.focus<int(ui.entries(game).size())){
            auto rect=ui.card(game,ui.focus,logicalWidth);rect.Y+=float(ui.scroll-scroll);
            if(rect.Y+rect.Height>=ui.top(game) && rect.Y<logicalHeight-48){focusRect=rect;focus=true;}
        }
        const bool composite=live||focus;
        HDC dest=target;
        if(composite){if(!frame.resize(width,height))return false;dest=frame.dc;}
        bool ok=BitBlt(dest,0,0,width,top,page.dc,0,0,SRCCOPY)!=FALSE;
        if(body)ok=(BitBlt(dest,0,top,width,body,page.dc,0,top+offset,SRCCOPY)!=FALSE) && ok;
        if(height>footer)ok=(BitBlt(dest,0,footer,width,height-footer,page.dc,0,footerSource,SRCCOPY)!=FALSE) && ok;
        if(ok && composite){
            Gdiplus::Bitmap image(width,height,width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(frame.pixels));
            Gdiplus::Graphics graph(&image);
            graph.SetPageUnit(Gdiplus::UnitPixel);
            graph.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graph.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            graph.ScaleTransform(scale,scale);
            if(live)ui.paintTrayOverlay(graph,game,logicalWidth,logicalHeight);
            if(focus){
                graph.SetClip(Gdiplus::RectF(16,ui.top(game)-1,logicalWidth-32.f,logicalHeight-48-ui.top(game)+1));
                Gdiplus::Pen border(art::rgb(0xC9BB9B),1);
                graph.DrawRectangle(&border,focusRect.X+1,focusRect.Y+1,focusRect.Width-2,focusRect.Height-2);
            }
            graph.Flush(Gdiplus::FlushIntentionSync);
            if(graph.GetLastStatus()!=Gdiplus::Ok)ok=false;
            if(ok)ok=BitBlt(target,0,0,width,height,frame.dc,0,0,SRCCOPY)!=FALSE;
        }
        return ok;
    }
};
}
