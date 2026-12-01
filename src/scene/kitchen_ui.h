#pragma once
#include "art.h"
#include <vector>
#include <cwctype>

namespace backkitchen {
using namespace drawing;
inline void text(Graphics& g,const std::wstring& s,float x,float y,float width,float size=14,unsigned color=0x51443A,bool bold=false,float height=28){
    FontFamily family(ui_font::name());Font font(&family,size,ui_font::style(bold),UnitPixel);
    SolidBrush brush(art::rgb(color));StringFormat format;format.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(s.c_str(),-1,&font,RectF(x,y,width,height),&format,&brush);
}
inline bool inside(RectF r,float x,float y){return x>=r.X && y>=r.Y && x<r.X+r.Width && y<r.Y+r.Height;}
inline bool onToolsTitle(float x,float y){return inside({22,15,70,36},x,y);}
inline void button(Graphics& g,RectF r,const std::wstring& label,bool on=false,bool enabled=true){
    art::roundBox(g,on?0x766043:0xE9DFC9,r.X,r.Y,r.Width,r.Height,7);
    text(g,label,r.X+10,r.Y+7,r.Width-16,13,enabled?(on?0xFFF8E7:0x5C4B3A):0xA99F8C,on,25);
}
enum class Kind {staple,item,recipe,base,secret};
struct Entry {Kind kind;int id;};
struct UI {
    int scroll=0,wardrobe=0,foodGroup=-1,recipeFilter=-1,focus=0;
    bool capturingKey=false;
    int settingsPage=0;
    std::wstring note,foodSearch;
    static constexpr const wchar_t* tabs[]={L"主食",L"调味",L"食材",L"装扮",L"图鉴",L"设置"};
    static Shelf shelfFor(int group){constexpr Shelf shelves[]={Shelf::cats,Shelf::hats,Shelf::pans,Shelf::spatulas};return shelves[std::clamp(group,0,3)];}
    float top(const Game& game) const{return game.kitchenTab>=4?122.f:(game.kitchenTab==0?198.f:(game.kitchenTab==2?226.f:182.f));}
    static RectF searchBox(int width){return {110,178,std::max(40.f,width-210.f),32};}
    static RectF clearSearchBox(int width){return {width-84.f,178,62,32};}
    std::wstring searchTerm() const {
        auto space=[](wchar_t c){return std::iswspace(c) || c==0x3000;};
        size_t first=0,last=foodSearch.size();while(first<last && space(foodSearch[first]))++first;while(last>first && space(foodSearch[last-1]))--last;
        return foodSearch.substr(first,last-first);
    }
    bool search(std::wstring value){if(foodSearch==value)return false;foodSearch=std::move(value);scroll=focus=0;note.clear();return true;}
    float rowHeight(const Game& game) const{return game.kitchenTab==4?144.f:126.f;}
    std::vector<Entry> entries(const Game& game) const {
        std::vector<Entry> out;
        if(game.kitchenTab==0){for(int i=0;i<stapleCount;++i)out.push_back({Kind::staple,i});}
        else if(game.kitchenTab==1 || game.kitchenTab==2){
            const auto query=searchTerm();
            for(int i=0;i<ingredientCount;++i)
                if(isSeasoning(i)==(game.kitchenTab==1) && (game.kitchenTab==1 || foodGroup<0 || ingredientGroup(i)==foodGroup) &&
                   (game.kitchenTab!=2 || query.empty() || std::wstring(catalog[i].name).find(query)!=std::wstring::npos))
                    out.push_back({Kind::item,i});
        }else if(game.kitchenTab==3){
            out.push_back({Kind::base,wardrobe});
            for(int i=ingredientCount;i<int(std::size(catalog));++i)if(catalog[i].shelf==shelfFor(wardrobe))out.push_back({Kind::item,i});
        }else if(game.kitchenTab<4){
            for(int i=0;i<recipeCount;++i)
                if(recipeFilter==-1 || (recipeFilter==-2?recipes[i].staple<0:recipes[i].staple==recipeFilter))
                    out.push_back({Kind::recipe,i});
            if(game.secretSpicyUnlocked && (recipeFilter==-1 ||
               (recipeFilter==-2?stapleNumber(game.firstSpicyStaples)>1:game.firstSpicyStaples==stapleBit(recipeFilter))))
                out.push_back({Kind::secret,0});
        }
        return out;
    }
    int maximum(const Game& game,int height) const {
        if(game.kitchenTab>=4)return 0;
        const int rows=(int(entries(game).size())+1)/2;
        return std::max(0,int(rows*rowHeight(game)-(height-48-top(game))));
    }
    void constrain(const Game& game,int height){scroll=std::clamp(scroll,0,maximum(game,height));}
    void moveScroll(const Game& game,int amount,int height){scroll+=amount;constrain(game,height);}
    void setTab(Game& game,int tab){game.kitchenTab=std::clamp(tab,0,5);game.dirty=true;scroll=0;focus=0;capturingKey=false;note.clear();}
    RectF card(const Game& game,int index,int width) const{
        const float w=(width-52.f)/2;
        return {20+(index%2)*(w+12),top(game)+(index/2)*rowHeight(game)-scroll,w,rowHeight(game)-12};
    }
    static std::wstring baseName(int group){
        constexpr const wchar_t* labels[]={L"黑猫",L"不戴头套",L"铁炒锅",L"铁锅铲"};return labels[group];
    }
    static bool baseOn(const Game& game,int group){
        for(const auto& item:catalog)if(item.shelf==shelfFor(group) && (game.equipped&item.mask))return false;
        return true;
    }
    void flipRegion(Game& game,int delta){game.regionPage=(game.regionPage+delta+5)%5;game.dirty=true;scroll=0;focus=-1;note.clear();}
    static PointF slotCenter(int s,int width,int height){
        const float area=std::max(175.f,height-375.f);
        if(s>=5)return {(s==5?.34f:.68f)*width,300+area*.13f};
        return {24+(s+.5f)*(width-48.f)/5,300+area*.66f+(s%2?2.f:0.f)};
    }
    static RectF slotBox(int slot,int width,int height){const auto p=slotCenter(slot,width,height);const float w=slot>=5?width*.30f:(width-48.f)/5-7;return {p.X-w/2,p.Y-(slot>=5?34.f:25.f),w,slot>=5?144.f:137.f};}
    static RectF slotPreference(int slot,int width,int height){const auto p=slotCenter(slot,width,height);const auto box=slotBox(slot,width,height);return {box.X+8,p.Y+80,box.Width-16,24};}
    bool guideRegion(Game& game,int r){
        if(game.ownsRegionIngredient(r)){game.placeRegion(r);note=L"已摆出本区拥有的调料。";return true;}
        setTab(game,1);auto list=entries(game);
        for(int n=0;n<int(list.size());++n)if(taste::regionFor(list[n].id)==r){focus=n;scroll=int((n/2)*rowHeight(game));break;}
        note=L"购买高亮的本区调料后，就能开始寻味。";return true;
    }
    static float regionFit(int height){return std::min(1.f,std::max(.45f,(height-122.f)/(650-122.f)));}
    static PointF settingsPoint(float x,float y,int width,int height){const float fit=regionFit(height);return {(x-width*(1-fit)/2)/fit,(y-122*(1-fit))/fit};}
    static RectF gestureChoice(int index,int width){const float w=(width-94.f)/2;return {40+index*(w+14),505,w,36};}
    void paintBiasSettings(Graphics& g,const Game& game,int width){
        text(g,L"下一阵加料的偏向概率",38,183,width-76.f,19,0x51443A,true,31);
        text(g,L"单盒偏向：选中该盒的概率；单菜偏向：所需的已摆料盒合计概率。",40,226,width-80.f,12,0x8C7A64,false,30);
        const float w=(width-80.f)/4;
        for(int n=0;n<4;++n){const float x=40+n*w;const bool selected=game.biasChance==biasRates[n];
            art::roundBox(g,selected?0xEEE5C9:0xFFFCF2,x,270,w-10,87,10);
            art::oval(g,biasColors[n],x+17,289,14,14);
            text(g,std::to_wstring(biasRates[n])+L"%",x+43,282,w-59,23,0x51443A,true,35);
            text(g,selected?L"当前档位":L"点击选择",x+17,326,w-27,12,0x8C7A64,false,22);
        }
        std::wstring goal=game.preferredSlot>=0?taste::dishes[game.preferredSlot]:(game.favorite>=0?catalog[game.favorite].name:(game.focusedRegion>=0?taste::names[game.focusedRegion]:L"未选择"));
        text(g,L"当前偏向："+goal,40,388,width-80.f,15,0x67563F,true,30);
        button(g,{40,433,225,34},L"取消当前偏向");
        text(g,L"在图鉴点击“偏向这道”，或点击桌面料盒选择目标。",40,490,width-80.f,12,0x8C7A64,false,26);
        text(g,L"同一料盒继续点击可升档：绿20% → 蓝40% → 黄80% → 红90% → 取消。",40,523,width-80.f,11.5f,0x8C7A64,false,36);
        text(g,L"场上没有其他候选料时，会从当前可用的料中抽取。",40,565,width-80.f,11,0x8C7A64,false,23);
        art::roundBox(g,0xEEE6D4,16,611,width-32.f,32,8);
        text(g,note.empty()?L"只影响下一阵加料抽选；菜品仍需满足实际用料与主食条件。":note,26,618,width-190.f,11.5f,0x7F705A,false,23);
        button(g,{width-145.f,614,115,26},L"恢复80%");
    }
    void paintSettings(Graphics& g,const Game& game,int width,int height){
        const float fit=regionFit(height);const auto saved=g.Save();
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        const auto& input=game.controls;
        button(g,{25,130,135,30},L"操作设置",settingsPage==0);
        button(g,{172,130,135,30},L"偏向概率",settingsPage==1);
        if(settingsPage==1){paintBiasSettings(g,game,width);g.Restore(saved);return;}
        art::roundBox(g,0xFFFCF2,22,170,width-44.f,143,11);
        text(g,L"颠锅方式",38,181,190,15,0x51443A,true,25);
        button(g,{40,215,190,33},L"鼠标颠锅",input.toss==TossControl::mouse);
        button(g,{242,215,190,33},L"按键颠锅",input.toss==TossControl::keyboard);
        button(g,{444,215,270,33},L"同时（鼠标＋按键）",input.toss==TossControl::both);
        text(g,L"颠锅按键："+keycode::label(input.key),40,263,285,14,0x67563F,true,28);
        button(g,{334,258,246,33},capturingKey?L"等待按键… Esc取消":L"点击后按一下键盘设置",capturingKey);
        text(g,L"启用按键后：颠锅键只颠锅，其余键继续加料；重锅按住蓄力，满后松开再按一次。",40,291,width-80.f,10.5f,0x8C7A64,false,20);
        art::roundBox(g,0xFFFCF2,22,327,width-44.f,112,11);
        text(g,L"鼠标点击加料",38,338,width-76.f,15,0x51443A,true,25);
        const float cell=(width-100.f)/3;
        for(int n=0;n<3;++n){const float x=42+n*cell;const bool checked=(input.mouseAdd&(1u<<n))!=0;
            art::roundBox(g,checked?0x75815D:0xEAE5D8,x,374,21,21,4);
            if(checked){art::line(g,0xFFFEF5,2,x+4,384,x+9,389);art::line(g,0xFFFEF5,2,x+9,389,x+17,379);}
            const wchar_t* names[]={L"左键",L"右键",L"中键"};text(g,names[n],x+31,373,cell-40,14,0x67563F,false,26);
        }
        text(g,L"勾选后，日常点击一次加一份。操作后厨、菜单或拖动猫猫时不加料。",40,407,width-80.f,11,0x8C7A64,false,22);
        art::roundBox(g,0xFFFCF2,22,453,width-44.f,131,11);
        text(g,L"鼠标颠锅手势",38,465,260,15,0x51443A,true,25);
        button(g,gestureChoice(0,width),L"匀速来回可触发",input.gesture==MouseGesture::uniform);
        button(g,gestureChoice(1,width),L"慢送快收可触发",input.gesture==MouseGesture::slowFast);
        text(g,L"左：匀速来回晃动；右：先慢慢送出，再快速收回。仅影响鼠标颠锅。",40,554,width-80.f,11,0x8C7A64,false,24);
        art::roundBox(g,0xEEE6D4,16,611,width-32.f,32,8);
        text(g,note.empty()?L"鼠标移出后厨可试颠；启用按键后，本页可直接按颠锅键测试。":note,26,618,width-190.f,11.5f,0x7F705A,false,23);
        button(g,{width-145.f,614,115,26},L"恢复默认");
        g.Restore(saved);
    }
    void paintRegions(Graphics& g,const Game& game,int width,int height){
        const float fit=regionFit(height);const auto saved=g.Save();
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        paintRegionCanvas(g,game,width,fit<1?650:height);g.Restore(saved);
    }
    void paintRegionCanvas(Graphics& g,const Game& game,int width,int height){
        const int r=game.regionPage,n=game.regionDone(r);const float nav=(width-40.f)/5;
        for(int region=0;region<5;++region){
            const float x=20+region*nav;const bool active=game.regionDisplayed(region);
            art::roundBox(g,r==region?0x766043:0xE9DFC9,x,128,nav-6,41,7);
            text(g,taste::shortNames[region],x+10,130,nav-20,13,r==region?0xFFFAEE:0x51443A,r==region,21);
            art::oval(g,active?0x98AD70:0xBEB6A4,x+11,155,5,5);
            text(g,active?L"寻味中":L"未摆料",x+22,150,nav-30,10,r==region?0xEFE5CF:0x8C7A64,false,17);
        }
        text(g,taste::names[r],23,178,width-250.f,18,0x51442F,true,26);
        text(g,L"全国寻味 "+std::to_wstring(std::count_if(game.regionServings.begin(),game.regionServings.end(),[](int x){return x>0;}))+L"/35",width-200.f,177,180,12,0x8C7A64);
        const float progressWidth=std::max(70.f,width-338.f);
        art::roundBox(g,0xDED9C5,24,210,progressWidth,10,5);
        if(n)art::roundBox(g,0x8AA26A,24,210,std::max(5.f,progressWidth*n/7),10,5);
        text(g,std::to_wstring(n)+L"/7 · "+std::to_wstring(n*100/7)+L"%",progressWidth+33,203,100,13,0x728154,true,25);
        const bool claimed=(game.claimedRegionRewards&(1u<<r))!=0;
        button(g,{width-224.f,204,204,29},claimed?L"礼盒 · 已领取":(n==7?L"礼盒 · 点击领取":L"礼盒 · 7/7解锁"),n==7,!claimed);
        text(g,taste::giftNames[r],width-224.f,235,204,10.5f,0x8C7A64,false,20);
        button(g,{22,237,137,31},game.focusedRegion==r?L"专攻中 · 取消":L"专攻本区",game.focusedRegion==r);
        if(!game.regionDisplayed(r))button(g,{169,237,220,31},game.ownsRegionIngredient(r)?L"一键摆出本区调料":L"去买本区调料");
        std::wstring tickets=L"门票：";for(int i=0;i<ingredientCount;++i)if(taste::regionFor(i)==r){if(tickets.size()>3)tickets+=L" / ";tickets+=catalog[i].name;}
        text(g,tickets,24,275,width-48.f,11.5f,0x8C7A64,false,20);
        for(int s=0;s<7;++s){
            const int id=r*7+s;const bool unlocked=game.regionServings[id]>0;
            const bool preferred=game.preferredSlot==id;const auto box=slotBox(s,width,height);
            art::roundBox(g,unlocked?(preferred?0xF1E7C9:0xFFFCF2):0xDAD8D0,box.X,box.Y,box.Width,box.Height,9);
            if(preferred){Pen border(art::rgb(biasColor(game.biasChance)),1.8f);g.DrawRectangle(&border,box.X+2,box.Y+2,box.Width-4,box.Height-4);}
            const auto p=slotCenter(s,width,height);const float zoom=s>=5?.96f:(s==4?.76f:.69f);
            auto save=g.Save();g.TranslateTransform(p.X,p.Y);g.ScaleTransform(zoom,zoom);
            if(unlocked){const auto visual=taste::iconAmounts(id,game.regionFirst[id]);art::servedDish(g,&visual,nullptr,game.regionStaples[id],36);}
            else{GraphicsPath silhouette;art::foamPanel(silhouette,-18,26,51,62);art::shape(g,silhouette,0xC4C1B7,0xA9A598,2);art::line(g,0xD9D6CD,2,-44,13,46,13);
                art::curve(g,0x898679,2,{-6,-8},{-8,-24},{8,-24},{6,-8});art::roundBox(g,0x9D998B,-9,-10,18,15,3);}
            g.Restore(save);
            const float cell=s>=5?width*.30f:(width-48.f)/5-7;
            const float labelY=p.Y+(s>=5?36:28);
            text(g,unlocked?taste::dishes[id]:L"未解锁",box.X+8,labelY,cell-16,unlocked?12.5f:12.f,unlocked?0x574735:0x807D72,true,20);
            const std::wstring detail=unlocked?L"×"+std::to_wstring(game.regionServings[id]):(r==0?taste::starterHints[s]:taste::flavorHints[s]);
            text(g,detail,box.X+8,labelY+21,cell-16,10.5f,unlocked?0x75815D:0x8B877A,false,26);
            const auto target=slotPreference(s,width,height);
            art::roundBox(g,unlocked?(preferred?0x766043:0xEEE6D6):(preferred?0xBAB6A8:0xC9C6BC),target.X,target.Y,target.Width,target.Height,5);
            text(g,preferred?L"偏向中 "+std::to_wstring(game.biasChance)+L"%":L"偏向这道",target.X+8,target.Y+3,target.Width-15,10.5f,preferred && unlocked?0xFFF8E7:0x665D4D,preferred,21);
        }
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        std::wstring status=note.empty()?L"实际下锅决定地区；满足条件时，优先解锁缺少的一碗。":note;
        if(note.empty() && game.preferredSlot>=0)status=L"偏向："+std::wstring(taste::dishes[game.preferredSlot])+L" · 下一阵所需料盒合计 "+std::to_wstring(game.biasChance)+L"%";
        text(g,status,26,height-32.f,width-200.f,11.5f,0x7F705A,false,24);
        button(g,{width-169.f,height-35.f,34,25},L"‹");text(g,std::to_wstring(r+1)+L"/5",width-126.f,height-32.f,49,12,0x74654D,true,23);
        button(g,{width-66.f,height-35.f,34,25},L"›");
    }
    void icon(Graphics& g,const Game& game,const art::TrayLayout& layout,Entry entry,RectF bounds) const{
        auto state=g.Save();g.SetClip(bounds,CombineModeIntersect);
        const float cx=bounds.X+bounds.Width/2,cy=bounds.Y+bounds.Height/2;
        if(entry.kind==Kind::staple){
            Portions plain{};
            const bool longNoodles=entry.id==riceNoodles || entry.id==wideNoodles;
            const int pieces=longNoodles?9:16;
            for(int n=0;n<pieces;++n){
                const float angle=n*2.39996f,r=std::sqrt((n+.5f)/pieces);
                const float x=cx+std::cos(angle)*r*(longNoodles?26:29),y=cy+std::sin(angle)*r*14;
                art::stapleMorsel(g,entry.id,x,y,entry.id==::rice?1.45f:1.15f,float((n*31)%140)-70,plain,0,255,n);
            }
        }else if(entry.kind==Kind::recipe || entry.kind==Kind::secret){
            const bool secret=entry.kind==Kind::secret;
            auto amounts=secret?game.firstSpicyRecipe:recipeSample(entry.id);
            const unsigned staples=secret?game.firstSpicyStaples:(game.servings[entry.id]?game.firstStaples[entry.id]:recipeStaples(entry.id));
            if(!secret && game.servings[entry.id])amounts=game.firstRecipe[entry.id];
            g.TranslateTransform(cx,cy+12);g.ScaleTransform(.77f,.77f);
            art::servedDish(g,&amounts,nullptr,staples);
        }else if(entry.kind==Kind::item && entry.id<ingredientCount){
            const auto& p=layout.trays[entry.id];g.TranslateTransform(cx,cy-5);
            const float zoom=1.55f/p.scale;g.ScaleTransform(zoom,zoom);g.TranslateTransform(-p.center.x,-p.center.y-4);
            art::tray(g,p,entry.id,game.biasedIngredient(entry.id),true,0,game.biasChance);
        }else{
            const Shelf shelf=entry.kind==Kind::base?shelfFor(entry.id):catalog[entry.id].shelf;
            const ItemMask mask=entry.kind==Kind::base?0:catalog[entry.id].mask;
            g.TranslateTransform(cx,cy);
            if(shelf==Shelf::pans){
                kitchen::Motion neutral;art::Bowl bowl(neutral);g.ScaleTransform(.52f,.52f);g.TranslateTransform(-190,-232);
                art::wokInterior(g,bowl,mask==agedWok?2:(mask==creamWok?1:0));art::wokFront(g,bowl,mask==agedWok?2:(mask==creamWok?1:0));
            }else if(shelf==Shelf::spatulas){
                g.TranslateTransform(26,-20);art::spatula(g,mask==wideSpatula?2:(mask==woodSpatula?1:0));
            }else{
                kitchen::Motion neutral;art::HeadSurface head(neutral);GraphicsPath face;head.outline(face);
                g.ScaleTransform(.39f,.39f);g.TranslateTransform(-191,-107);
                const ItemMask outfit=shelf==Shelf::cats?mask:mask|(game.equipped&orangeCat);
                art::dressedCat(g,(outfit&orangeCat)!=0,false,head,face,outfit);
            }
        }
        g.Restore(state);
    }
    void paint(Graphics& g,const Game& game,int width,int height){
        const art::TrayLayout layout(game.equipped);
        constrain(game,height);
        g.Clear(art::rgb(0xF7F1E3));g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        text(g,L"后厨",22,15,200,28,0x42382F,true,42);
        text(g,L"选主食 · 摆料盒 · 换装 · 收集招牌",24,53,width-240.f,12,0x8C7A64,false,20);
        art::roundBox(g,0xEEE0B7,width-205.f,22,183,35,11);
        text(g,std::to_wstring(game.coins)+L" 金币",width-193.f,29,164,15,0x75572C,true);
        const float tabWidth=(width-40.f)/6;
        for(int i=0;i<6;++i){
            std::wstring label=tabs[i];
            if(i==4){
                const auto unlocked=std::count_if(game.regionServings.begin(),game.regionServings.end(),[](int n){return n>0;});
                label+=L"（"+std::to_wstring(unlocked)+L"/35）";
            }
            button(g,{20+i*tabWidth,80,tabWidth-6,36},label,i==game.kitchenTab);
        }
        if(game.kitchenTab==4){paintRegions(g,game,width,height);return;}
        if(game.kitchenTab==5){paintSettings(g,game,width,height);return;}
        if(game.kitchenTab==0){
            constexpr const wchar_t* labels[]={L"按序单独炒",L"概率单独炒",L"混合炒 · 总量不变"};
            const float w=(width-40.f)/3;
            for(int i=0;i<3;++i)button(g,{20+i*w,130,w-8,36},labels[i],i==int(game.stapleMode));
            text(g,L"勾选一种或多种主食。修改从下一锅生效，混合时按种类均分一锅份量。",22,174,width-44.f,12,0x8C7A64,false,20);
        }else if(game.kitchenTab==1){
            text(g,L"勾选即摆出；点右侧色点偏向：绿20% / 蓝40% / 黄80% / 红90%。",22,140,width-44.f,13,0x8C7A64);
        }else if(game.kitchenTab==2){
            constexpr const wchar_t* labels[]={L"全部",L"基础百搭",L"肉类海鲜",L"特色风味"};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i],foodGroup==i-1);
            text(g,L"搜索食材",22,185,83,13,0x67563F,true,24);
            const auto box=searchBox(width);art::roundBox(g,0xFFFCF2,box.X,box.Y,box.Width,box.Height,7);
            text(g,foodSearch.empty()?L"输入名称，例如：肉、虾、鸡蛋":foodSearch,box.X+8,185,box.Width-16,13,foodSearch.empty()?0xA2957F:0x51443A,false,23);
            button(g,clearSearchBox(width),L"清空");
        }else if(game.kitchenTab==3){
            constexpr const wchar_t* labels[]={L"猫猫",L"头套",L"锅",L"锅铲"};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i],wardrobe==i);
        }else{
            const wchar_t* labels[]={L"全部",L"米饭",L"泡面",L"米粉",L"河粉",L"年糕",L"炒饼",L"混合"};
            const float w=(width-40.f)/8;
            for(int i=0;i<8;++i)button(g,{20+i*w,130,w-5,36},labels[i],recipeFilter==(i==0?-1:(i==7?-2:i-1)));
        }
        auto items=entries(game);
        auto content=g.Save();g.SetClip(RectF(16,top(game)-1,width-32.f,height-48-top(game)+1));
        if(game.kitchenTab==2 && items.empty())text(g,L"没有匹配的食材，试试其他名称或分类。",30,top(game)+35,width-60.f,15,0x8C7A64,false,35);
        for(int i=0;i<int(items.size());++i){
            auto r=card(game,i,width);if(r.Y+r.Height<top(game) || r.Y>height-48)continue;
            const auto e=items[i];bool on=false,owned=true;std::wstring name,description;
            if(e.kind==Kind::staple){on=(game.selectedStaples&stapleBit(e.id))!=0;owned=game.ownsStaple(e.id);name=stapleNames[e.id];description=stapleDescriptions[e.id];}
            else if(e.kind==Kind::recipe){on=game.targetRecipe==e.id;name=recipes[e.id].name;description=recipes[e.id].hint;}
            else if(e.kind==Kind::secret){name=spicyDishName;description=L"全辣配比触发，首次作品已留存。";}
            else if(e.kind==Kind::base){on=baseOn(game,e.id);name=baseName(e.id);description=L"默认外观，随时可以换回。";}
            else{const auto& d=catalog[e.id];on=(game.equipped&d.mask)!=0;owned=(game.owned&d.mask)!=0;name=d.name;description=d.description;
                if(d.shelf==Shelf::pans)description=L"此外观 "+std::to_wstring(d.mask==agedWok?3:2)+L"阶；当前最高 "+std::to_wstring(game.panTier())+L"阶，"+(game.capacity()==INT_MAX?L"容量无上限":L"容量 "+std::to_wstring(game.capacity())+L" 份");
                if(d.shelf==Shelf::spatulas)description=L"此外观 "+std::to_wstring(d.mask==wideSpatula?3:2)+L"阶；当前最高 "+std::to_wstring(game.spatulaTier())+L"阶\n"+std::to_wstring(game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0))+L"% 镬气+"+std::to_wstring(game.spatulaTier()==3?5:(game.spatulaTier()==2?3:0))+L"，省力"+std::to_wstring((game.spatulaTier()-1)*15)+L"%";
            }
            if(e.kind==Kind::base && e.id==2)description=L"一阶外观；当前最高 "+std::to_wstring(game.panTier())+L"阶性能，换外观不降阶。";
            if(e.kind==Kind::base && e.id==3)description=L"一阶外观；当前最高 "+std::to_wstring(game.spatulaTier())+L"阶性能，换外观不降阶。";
            art::roundBox(g,on?0xE7EACF:0xFFFCF2,r.X,r.Y,r.Width,r.Height,11);
            if(i==focus){Pen border(art::rgb(0xC9BB9B),1);g.DrawRectangle(&border,r.X+1,r.Y+1,r.Width-2,r.Height-2);}
            if(e.kind!=Kind::recipe && e.kind!=Kind::secret){
                art::roundBox(g,on?0x75815D:0xEAE5D8,r.X+12,r.Y+14,20,20,4);
                if(on){art::line(g,0xFFFEF5,2.1f,r.X+17,r.Y+24,r.X+21,r.Y+28);art::line(g,0xFFFEF5,2.1f,r.X+21,r.Y+28,r.X+28,r.Y+19);}
            }
            icon(g,game,layout,e,{r.X+29,r.Y+24,88,r.Height-28});
            text(g,name,r.X+123,r.Y+12,r.Width-143,16,0x483E32,true,25);
            text(g,description,r.X+123,r.Y+41,r.Width-140,11.5f,0x8B7A63,false,34);
            if(e.kind==Kind::recipe){
                const auto& reward=recipeRewards[e.id];
                const std::wstring status=game.servings[e.id]?L"已收录 · "+std::to_wstring(game.servings[e.id])+L" 份":
                    (reward.first==FirstReward::bonusCoins?L"未解锁 · 首创+"+std::to_wstring(reward.bonus):L"未解锁 · 装扮资格");
                text(g,status,r.X+123,r.Y+84,140,12,game.servings[e.id]?0x73815B:0xA39785);
                button(g,{r.X+r.Width-124,r.Y+r.Height-36,112,28},recipes[e.id].staple<0?L"选择混合主食":(on?L"取消偏向":L"偏向这道"),on);
            }else if(e.kind==Kind::secret){
                text(g,L"彩蛋已收录",r.X+123,r.Y+84,140,12,0x73815B);
            }else if(e.kind==Kind::staple && !owned){
                button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},std::to_wstring(staplePrices[e.id])+L" 金币解锁",false,game.coins>=staplePrices[e.id]);
            }else if(e.kind==Kind::item){
                const auto& d=catalog[e.id];
                if(!owned && taste::giftRegion(d.mask)>=0){const int source=taste::giftRegion(d.mask);text(g,std::wstring(taste::shortNames[source])+L" 100% 解锁",r.X+123,r.Y+r.Height-32,r.Width-137,11,0xA39785);}
                else if(!owned)button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},std::to_wstring(d.price)+L" 金币购买",false,game.coins>=d.price);
                else text(g,on?(d.shelf==Shelf::ingredients?L"已摆出":L"已装备"):L"已拥有",r.X+123,r.Y+r.Height-30,160,12,on?0x728154:0xA2957F);
                if(e.id<ingredientCount && owned){
                    const bool biased=game.biasedIngredient(e.id);art::oval(g,biased?biasColor(game.biasChance):0xC1B8A6,r.X+r.Width-26,r.Y+17,10,10);
                    if(biased)text(g,std::to_wstring(game.biasChance)+L"%",r.X+r.Width-67,r.Y+12,40,11,0x8C7A64,true,23);
                }
            }else text(g,e.kind==Kind::staple?(on?L"已选中":L"未选中"):(on?L"使用中":L"默认可用"),r.X+123,r.Y+r.Height-30,170,12,on?0x728154:0xA2957F);
        }
        g.Restore(content);
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        std::wstring footer=note;
        if(footer.empty()){
            if(game.kitchenTab==0)footer=L"正在炒："+stapleText(game.potStaples)+L"    下锅范围："+stapleText(game.selectedStaples);
            else if(game.kitchenTab==2)footer=L"找到 "+std::to_wstring(items.size())+L" 种食材；名称搜索与当前分类同时生效。";
            else if(game.kitchenTab==4)footer=L"偏向只影响已摆出的配料和已勾选的主食，选择会一直保留。";
            else if(game.kitchenTab==3 && wardrobe==2)footer=L"永久生效 "+std::to_wstring(game.panTier())+L"阶锅："+(game.capacity()==INT_MAX?std::wstring(L"容量无上限"):L"容量 "+std::to_wstring(game.capacity())+L"份")+L"；重锅最高补贴 +"+std::to_wstring(heavyRewardCoins[game.panTier()]);
            else if(game.kitchenTab==3 && wardrobe==3)footer=L"永久生效 "+std::to_wstring(game.spatulaTier())+L"阶铲：镬气概率 "+std::to_wstring(game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0))+L"%；蓄力加快 "+std::to_wstring((game.spatulaTier()-1)*15)+L"%，普通锅翻炒次数不变。";
            else footer=L"购买后自动摆出，取消勾选可收起。所有选择都会保存。";
        }
        text(g,footer,26,height-32.f,width-52.f,11.5f,0x7F705A,false,24);
    }
    bool activate(Game& game,Entry e,bool star=false){
        note.clear();
        if(e.kind==Kind::staple){
            if(!game.ownsStaple(e.id)){
                if(!game.buyStaple(e.id)){note=L"金币不足，再炒几份就能解锁。";return false;}
                note=L"主食已解锁，勾选后从下一锅生效。";return true;
            }
            if(!game.toggleStaple(e.id)){note=L"至少保留一种主食。";return false;}
            note=L"主食选择已保存，从下一锅生效。";return true;
        }
        if(e.kind==Kind::recipe){
            if(recipes[e.id].staple<0){game.targetRecipe=-1;setTab(game,0);note=L"勾选两种或更多主食，再选择混合炒。";return true;}
            game.preferRecipe(e.id);note=game.targetRecipe>=0?L"已偏向："+std::wstring(recipes[e.id].name):L"已取消菜谱偏向。";return true;
        }
        if(e.kind==Kind::secret){note=L"已记录小红椒头套资格，外观加入后会补齐。";return false;}
        if(e.kind==Kind::base){
            for(const auto& d:catalog)if(d.shelf==shelfFor(e.id))game.equipped&=~d.mask;
            game.dirty=true;return true;
        }
        if(star){
            if(!game.prefer(e.id)){note=L"请先勾选摆出这味料，再设置偏向。";return false;}
            return true;
        }
        const int source=taste::giftRegion(catalog[e.id].mask);
        if(source>=0 && !(game.owned&catalog[e.id].mask)){setTab(game,4);game.regionPage=source;note=L"集齐本区 7 碗，即可在礼盒领取。";return true;}
        if(!game.select(catalog[e.id])){note=L"金币不足，再炒几份就能买到。";return false;}
        return true;
    }
    bool click(Game& game,float x,float y,int width,int height){
        const float tabWidth=(width-40.f)/6;
        if(y>=80 && y<116 && x>=20 && x<width-20){setTab(game,int((x-20)/tabWidth));return true;}
        if(game.kitchenTab==5){
            const auto p=settingsPoint(x,y,width,height);x=p.X;y=p.Y;
            if(inside({25,130,135,30},x,y) || inside({172,130,135,30},x,y)){settingsPage=x<170?0:1;capturingKey=false;note.clear();return false;}
            if(settingsPage==1){
                const float w=(width-80.f)/4;
                for(int n=0;n<4;++n)if(inside({40+n*w,270,w-10,87},x,y)){game.setBiasChance(biasRates[n]);note=L"下一阵加料偏向概率已设为 "+std::to_wstring(game.biasChance)+L"%。";return true;}
                if(inside({40,433,225,34},x,y)){game.clearBias();note=L"已取消当前偏向。";return true;}
                if(inside({width-145.f,614,115,26},x,y)){game.setBiasChance(80);note=L"偏向概率已恢复80%。";return true;}
                return false;
            }
            if(inside({40,215,190,33},x,y)){game.controls.toss=TossControl::mouse;capturingKey=false;game.dirty=true;note=L"已切换鼠标颠锅。";return true;}
            if(inside({242,215,190,33},x,y)){game.controls.toss=TossControl::keyboard;capturingKey=false;game.dirty=true;note=L"已切换按键颠锅："+keycode::label(game.controls.key);return true;}
            if(inside({444,215,270,33},x,y)){game.controls.toss=TossControl::both;capturingKey=false;game.dirty=true;note=L"鼠标和 "+keycode::label(game.controls.key)+L" 均可颠锅。";return true;}
            if(inside({334,258,246,33},x,y)){capturingKey=true;note=L"按一下想设置的键；Esc取消，支持单个键位。";return false;}
            for(int n=0;n<2;++n)if(inside(gestureChoice(n,width),x,y)){game.controls.gesture=n==0?MouseGesture::uniform:MouseGesture::slowFast;capturingKey=false;game.dirty=true;note=n==0?L"鼠标颠锅已设为：匀速来回可触发。":L"鼠标颠锅已设为：慢送快收可触发。";return true;}
            for(int n=0;n<3;++n)if(inside({42+n*(width-100.f)/3,367,(width-100.f)/3-10,39},x,y)){game.controls.mouseAdd^=1u<<n;game.dirty=true;note=L"鼠标加料选项已保存。";return true;}
            if(inside({width-145.f,614,115,26},x,y)){game.controls={};capturingKey=false;game.dirty=true;note=L"已恢复默认操作设置。";return true;}
            return false;
        }
        if(game.kitchenTab==4){
            const float fit=regionFit(height);
            if(fit<1){x=(x-width*(1-fit)/2)/fit;y=(y-122*(1-fit))/fit;height=650;}
            for(int s=0;s<7;++s)if(inside(slotPreference(s,width,height),x,y)){const int id=game.regionPage*7+s;game.preferDish(id);note=game.preferredSlot>=0?L"已偏向："+std::wstring(taste::dishes[id])+L"，所需的已摆料盒合计 "+std::to_wstring(game.biasChance)+L"%。":L"已取消单菜偏向。";return true;}
            if(y>=128 && y<169 && x>=20 && x<width-20){game.regionPage=std::clamp(int((x-20)/((width-40.f)/5)),0,4);game.dirty=true;note.clear();return true;}
            const int r=game.regionPage;
            if(inside({22,237,137,31},x,y)){game.focusRegion(r);note=game.focusedRegion==r?L"已专攻本区，只加权已摆出的料盒与已勾选主食。":L"已取消专攻。";return true;}
            if(!game.regionDisplayed(r) && inside({169,237,220,31},x,y))return guideRegion(game,r);
            if(inside({width-224.f,204,204,29},x,y)){if(game.claimRegion(r)){note=L"已领取："+std::wstring(taste::giftNames[r])+L"，可去装扮页装备。";return true;}return false;}
            if(inside({width-169.f,height-35.f,34,25},x,y)){flipRegion(game,-1);return true;}
            if(inside({width-66.f,height-35.f,34,25},x,y)){flipRegion(game,1);return true;}
            return false;
        }
        if(y>=130 && y<166 && x>=20 && x<width-20){
            if(game.kitchenTab==0){game.setMode(StapleMode(std::clamp(int((x-20)/((width-40.f)/3)),0,2)));note=L"炒法已保存，从下一锅生效。";return true;}
            int count=game.kitchenTab==4?8:4,index=std::clamp(int((x-20)/((width-40.f)/count)),0,count-1);
            if(game.kitchenTab==2)foodGroup=index-1;
            else if(game.kitchenTab==3)wardrobe=index;
            else if(game.kitchenTab==4)recipeFilter=index==0?-1:(index==7?-2:index-1);
            else return false;
            scroll=0;focus=0;note.clear();return false;
        }
        if(game.kitchenTab==2 && inside(clearSearchBox(width),x,y)){search(L"");return false;}
        if(y<top(game) || y>=height-48)return false;
        auto items=entries(game);
        for(int i=0;i<int(items.size());++i){
            const auto r=card(game,i,width);if(!inside(r,x,y))continue;
            focus=i;const auto e=items[i];
            if(e.kind==Kind::staple && !game.ownsStaple(e.id) &&
               !inside({r.X+r.Width-122,r.Y+r.Height-34,110,27},x,y))return false;
            if(e.kind==Kind::item && taste::giftRegion(catalog[e.id].mask)<0 && !(game.owned&catalog[e.id].mask) &&
               !inside({r.X+r.Width-122,r.Y+r.Height-34,110,27},x,y))return false;
            return activate(game,e,e.kind==Kind::item && e.id<ingredientCount && x>r.X+r.Width-44 && y<r.Y+38);
        }
        return false;
    }
    bool key(Game& game,unsigned key,int height){
        if(game.kitchenTab==4 && (key==keycode::left || key==keycode::right)){flipRegion(game,key==keycode::right?1:-1);return true;}
        if(key==keycode::left || key==keycode::right){setTab(game,(game.kitchenTab+(key==keycode::right?1:5))%6);return true;}
        auto items=entries(game);if(items.empty())return false;
        if(key==keycode::up || key==keycode::down){
            focus=std::clamp(focus+(key==keycode::down?2:-2),0,int(items.size())-1);
            const float y=top(game)+(focus/2)*rowHeight(game);
            if(y-scroll<top(game))scroll=int(y-top(game));
            if(y-scroll+rowHeight(game)>height-48)scroll=int(y+rowHeight(game)-(height-48));
            constrain(game,height);return false;
        }
        if(key==keycode::space || key==keycode::enter)return activate(game,items[std::clamp(focus,0,int(items.size())-1)]);
        return false;
    }
};
}
