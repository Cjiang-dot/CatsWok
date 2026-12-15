#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include "core/game.h"
#include "scene/art.h"
#include "platform/windows/kitchen_render.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include "../fixture_content.h"

using namespace backkitchen;
void require(bool pass,const char* message){if(!pass){std::fprintf(stderr,"%s\n",message);std::exit(1);}}
void direct(Raster& image,UI ui,const Game& game,float scale){
    Gdiplus::Bitmap bitmap(image.width,image.height,image.width*4,PixelFormat32bppPARGB,static_cast<BYTE*>(image.pixels));
    Gdiplus::Graphics graph(&bitmap);graph.ScaleTransform(scale,scale);
    ui.paint(graph,game,int(std::lround(image.width/scale)),int(std::lround(image.height/scale)));
    graph.Flush(Gdiplus::FlushIntentionSync);
    require(graph.GetLastStatus()==Gdiplus::Ok,"Direct page rendering failed");
}
void compare(const Raster& a,const Raster& b,int tab,int scroll,float scale){
    GdiFlush();const auto* left=static_cast<const unsigned*>(a.pixels);const auto* right=static_cast<const unsigned*>(b.pixels);
    int different=0;
    for(int i=0;i<a.width*a.height;++i){
        bool changed=false;
        for(int c=0;c<3;++c)changed|=std::abs(int((left[i]>>(8*c))&255)-int((right[i]>>(8*c))&255))>12;
        different+=changed;
    }
    const double fraction=double(different)/(a.width*a.height);
    std::printf("Cache image tab %d, scroll %d, scale %.1f: %.3f%% differing pixels.\n",tab,scroll,scale,fraction*100);
    require(fraction<.006,"Cached viewport differs from the direct UI rendering");
}
int main(){
    i18n::selectLanguages({"zh-CN"});
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token;
    require(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok,"Graphics startup failed");
    {
        ScrollAnimation scroll;
        for(int i=0;i<120;++i)scroll.add(.45,1000);
        require(std::abs(scroll.target-54)<1e-8,"Fractional wheel deltas were discarded");
        for(int i=0;i<120;++i){const double before=scroll.position;scroll.step(1./120);require(scroll.position>=before && scroll.position<=scroll.target,"Scroll animation overshot its target");}
        require(!scroll.active() && std::abs(scroll.position-54)<1e-8,"Scroll animation never settled");
        scroll.add(9999,500);require(scroll.target==500,"Scroll exceeds the page bottom");
        scroll.add(-9999,500);require(scroll.target==0,"Scroll exceeds the page top");
        ScrollAnimation a,b;a.add(500,1000);b.add(500,1000);
        for(int i=0;i<10;++i)a.step(.01);
        for(int i=0;i<5;++i)b.step(.02);
        require(std::abs(a.position-b.position)<1e-8,"Scroll speed depends on the animation frame rate");
        scroll.jump(800);scroll.constrain(200);require(scroll.position==200 && scroll.target==200,"Resizing does not clamp scrolling");

        Game game(std::filesystem::temp_directory_path()/(L"CatKitchen-cache-never-save-"+std::to_wstring(GetCurrentProcessId())+L".txt"));
        game.dishServings[0]=2;game.dishServings[18]=1;game.dishFirst[18][fixture::food("soy")]=5;game.dishStaples[18]=Staples(fixture::base("instant-noodles"));
        UI ui;ui.focus=-1;
        for(float scale:{1.f,2.5f}){
            const int width=int(803*scale),height=int(650*scale);
            Raster expected,actual;require(expected.resize(width,height) && actual.resize(width,height),"Page allocation failed");
            for(int tab=0;tab<6;++tab){
                game.kitchenTab=tab;ui.scroll=0;PageCache cache;
                for(int position:{0,54,ui.maximum(game,650)}){
                    ui.scroll=std::min(position,ui.maximum(game,650));direct(expected,ui,game,scale);
                    require(cache.draw(actual.dc,ui,game,width,height,scale,ui.scroll),"Cached page cannot draw");
                    compare(expected,actual,tab,ui.scroll,scale);
                }
                require(cache.builds==1,"Scrolling rebuilt the cached icons and text");
                ui.focus=2;cache.draw(actual.dc,ui,game,width,height,scale,ui.scroll);
                require(cache.builds==1,"Focus movement rebuilt the page");ui.focus=-1;
                ++game.coins;cache.draw(actual.dc,ui,game,width,height,scale,ui.scroll);
                require(cache.builds==2,"Coin changes leave stale cached content");
                ++game.dishServings[2];cache.draw(actual.dc,ui,game,width,height,scale,ui.scroll);
                require(cache.builds==3,"Unlocking a recipe leaves stale album statistics");
                ui.note=L"缓存更新检查";cache.draw(actual.dc,ui,game,width,height,scale,ui.scroll);
                require(cache.builds==4,"Footer changes leave stale cached content");ui.note.clear();
                if(tab==2){
                    const auto before=PageCache::fingerprint(ui,game,width,height,scale);ui.search(L"肉");ui.focus=-1;
                    require(before!=PageCache::fingerprint(ui,game,width,height,scale),"Search query leaves the page cache stale");
                    direct(expected,ui,game,scale);require(cache.draw(actual.dc,ui,game,width,height,scale,0),"Search result cache cannot draw");compare(expected,actual,tab,0,scale);
                    ui.search(L"找不到");ui.focus=-1;direct(expected,ui,game,scale);require(cache.draw(actual.dc,ui,game,width,height,scale,0),"Empty-search cache cannot draw");compare(expected,actual,tab,0,scale);
                    ui.search(L"");
                }
            }
        }

        game.kitchenTab=5;ui.settingsPage=3;ui.selectedTrays.clear();ui.dragMoves.clear();
        ui.traySettles.clear();ui.note.clear();
        {
            const auto base=PageCache::fingerprint(ui,game,803,650,2.5f);
            ui.dragResidual={7.f,-3.f};
            require(base==PageCache::fingerprint(ui,game,803,650,2.5f),
                    "A sub-cell tray offset rebuilt the cached page");
            ui.dragResidual={};ui.traySettleFrame+=9;
            require(base==PageCache::fingerprint(ui,game,803,650,2.5f),
                    "A settle animation frame rebuilt the cached page");
            ui.traySettles[0]={1.0,false};
            require(base!=PageCache::fingerprint(ui,game,803,650,2.5f),
                    "A new settling tray left the cached page stale");
            ui.traySettles.clear();
            require(base==PageCache::fingerprint(ui,game,803,650,2.5f),
                    "Removing a settling tray left the cached page stale");

            constexpr float scale=2.f;
            Raster first,moving;
            require(first.resize(1606,1040) && moving.resize(1606,1040),"Tray render allocation failed");
            const art::TrayLayout layout(game);
            require(!layout.order.empty(),"Tray fixture has no visible tray");
            const int tray=layout.order.front();
            ui.dragTray=tray;
            ui.selectedTrays.insert(tray);
            ui.dragValid=true;
            PageCache cache;
            auto draw=[&](Raster& image){
                require(cache.draw(image.dc,ui,game,image.width,image.height,scale,0),
                        "The live tray overlay could not render");
            };
            draw(first);
            ui.dragResidual={7.f,-3.f};
            draw(moving);
            GdiFlush();
            const auto area=ui.trayOverlayBounds(game,803,520);
            const auto* a=static_cast<const unsigned*>(first.pixels);
            const auto* b=static_cast<const unsigned*>(moving.pixels);
            unsigned changed=0;
            for(int y=0;y<first.height;++y)for(int x=0;x<first.width;++x){
                const auto i=y*first.width+x;
                if((a[i]&0xffffffu)==(b[i]&0xffffffu))continue;
                ++changed;
                require(x>=int(area.X*scale)-1 && x<=int((area.X+area.Width)*scale)+1 &&
                        y>=int(area.Y*scale)-1 && y<=int((area.Y+area.Height)*scale)+1,
                        "A tray repaint escaped the board");
            }
            require(changed>100,"A sub-cell drag failed to move rendered tray pixels before the first grid step");
            const auto start=std::chrono::steady_clock::now();
            for(int frame=0;frame<600;++frame){
                auto target=layout.positions[tray];
                target.gx+=(frame/30)%2;
                ui.dragMoves[tray]=target;
                ui.dragValid=frame%40<20;
                ui.dragResidual={float(frame%17-8),float(frame%7-3)};
                ui.traySettles[tray]={0.,false};
                ui.traySettleTime=.01*(frame%30);
                draw(moving);
            }
            require(cache.builds==1,"Moving or settling a live tray rebuilt the cached page");
            const auto elapsed=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start);
            std::printf("600 live tray paints at 200%% DPI, %u cached page build, %.2f ms/paint.\n",
                        cache.builds,elapsed.count()/600);
            ui.cancelPointer();
            ui.selectedTrays.clear();
            ui.traySettles.clear();
        }

        game.kitchenTab=4;ui.scroll=54;ui.focus=-1;
        constexpr int width=2007,height=1625;constexpr float scale=2.5f;
        Raster destination;require(destination.resize(width,height),"Benchmark allocation failed");PageCache cache;
        cache.draw(destination.dc,ui,game,width,height,scale,ui.scroll);
        const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<8;++i){
            Gdiplus::Bitmap image(width,height,PixelFormat32bppPARGB);
            {Gdiplus::Graphics graph(&image);graph.ScaleTransform(scale,scale);ui.paint(graph,game,803,650);}
            Gdiplus::Graphics graph(destination.dc);graph.DrawImage(&image,0,0,width,height);
        }
        GdiFlush();const auto directEnd=std::chrono::steady_clock::now();
        for(int i=0;i<200;++i)require(cache.draw(destination.dc,ui,game,width,height,scale,i*4),"Warm cached scroll failed");
        GdiFlush();const auto end=std::chrono::steady_clock::now();
        const double oldMs=std::chrono::duration<double,std::milli>(directEnd-start).count()/8;
        const double newMs=std::chrono::duration<double,std::milli>(end-directEnd).count()/200;
        std::printf("240-DPI album rendering: previous %.3f ms/frame, cached %.3f ms/frame, %.1fx speedup.\n",oldMs,newMs,oldMs/newMs);
        require(cache.builds==1,"Repeated warm scrolling invalidates the page");
        require(newMs<oldMs*.5,"Cached scrolling does not materially reduce paint cost");
        std::puts("Smooth scrolling, page bounds, all six kitchen pages, cache invalidation and render performance passed.");
    }
    Gdiplus::GdiplusShutdown(token);
}
