#pragma once
#include "core/messages.h"
#include "art.h"
#include <vector>
#include <cwctype>
namespace backkitchen {
using namespace drawing;
inline void text(Graphics& g,const std::wstring& s,float x,float y,float width,float size=14,unsigned color=0x51443A,bool bold=false,float height=28){
    ui_font::TextFont font(s,size,bold);
    SolidBrush brush(art::rgb(color));StringFormat format;format.SetTrimming(StringTrimmingEllipsisCharacter);
    g.DrawString(s.c_str(),-1,&font.font,RectF(x,y,width,height),&format,&brush);
}
inline bool inside(RectF r,float x,float y){return x>=r.X && y>=r.Y && x<r.X+r.Width && y<r.Y+r.Height;}
inline bool onToolsTitle(float x,float y){return inside({22,15,112,36},x,y);}
inline void button(Graphics& g,RectF r,const std::wstring& label,bool on=false,bool enabled=true){
    art::roundBox(g,on?0x766043:0xE9DFC9,r.X,r.Y,r.Width,r.Height,7);
    text(g,label,r.X+10,r.Y+7,r.Width-16,13,enabled?(on?0xFFF8E7:0x5C4B3A):0xA99F8C,on,25);
}
enum class Kind {staple,item,base};
struct Entry {Kind kind;int id;};
struct UI {
    int scroll=0,wardrobe=0,foodGroup=-1,focus=0;
    int packIndex=0,detailPage=0;
    bool reloadRequested=false,folderRequested=false;
    std::vector<plugins::Preference> pending;
    bool capturingKey=false;
    int settingsPage=0;
    std::wstring note,foodSearch;
    static constexpr i18n::Message tabs[]={msg::bases,msg::seasonings,msg::ingredients,msg::wardrobe,msg::recipes,msg::settings};
    static plugins::Kind shelfFor(int group){return plugins::Kind(std::clamp(group,0,3));}
    static plugins::Handle handle(const Game& game,Entry e){
        if(e.kind==Kind::base)return game.registry->defaults.at(e.id);
        return game.kitchenTab==3?plugins::Handle(e.id):game.foodHandle(e.id);
    }
    float top(const Game& game) const{return game.kitchenTab>=4?122.f:(game.kitchenTab==0?198.f:(game.kitchenTab==2?226.f:182.f));}
    static RectF searchBox(int width){return {110,178,std::max(40.f,width-210.f),32};}
    static RectF clearSearchBox(int width){return {width-84.f,178,62,32};}
    static std::wstring foldSearch(std::wstring text) {
        for(auto& c:text)if(c>=L'A' && c<=L'Z')c+=L'a'-L'A';
        return text;
    }
    std::wstring searchTerm() const {
        auto space=[](wchar_t c){return std::iswspace(c) || c==0x3000;};
        size_t first=0,last=foodSearch.size();while(first<last && space(foodSearch[first]))++first;while(last>first && space(foodSearch[last-1]))--last;
        return foldSearch(foodSearch.substr(first,last-first));
    }
    bool search(std::wstring value){if(foodSearch==value)return false;foodSearch=std::move(value);scroll=focus=0;note.clear();return true;}
    float rowHeight(const Game& game) const{return game.kitchenTab==4?144.f:126.f;}
    std::vector<Entry> entries(const Game& game) const {
        std::vector<Entry> out;
        if(game.kitchenTab==0){for(int i=0;i<stapleCount();++i)out.push_back({Kind::staple,i});}
        else if(game.kitchenTab==1 || game.kitchenTab==2){
            const auto query=searchTerm();
            for(int i=0;i<ingredientCount();++i)
                if(isSeasoning(i)==(game.kitchenTab==1) && (game.kitchenTab==1 || foodGroup<0 || ingredientGroup(i)==foodGroup) &&
                   (game.kitchenTab!=2 || query.empty() || foldSearch(ingredient(i).name).find(query)!=std::wstring::npos))
                    out.push_back({Kind::item,i});
        }else if(game.kitchenTab==3){
            out.push_back({Kind::base,wardrobe});
            for(auto h:game.registry->of(shelfFor(wardrobe)))if(h!=game.registry->defaults[wardrobe])out.push_back({Kind::item,int(h)});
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
    static std::wstring capacityText(const Game& game) {
        return game.capacity()==INT_MAX ? msg::unlimitedCapacity.wide() : msg::capacityPortions.format(game.capacity());
    }
    static std::wstring baseName(int group){
        constexpr i18n::Message labels[]={msg::blackCat,msg::noHat,msg::ironWok,msg::ironSpatula};return labels[group].wide();
    }
    static bool baseOn(const Game& game,int group){
        return game.inventory.slot(shelfFor(group))==game.registry->defaults[group];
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
        if(game.ownsRegionIngredient(r)){game.placeRegion(r);note=msg::regionSeasoningsPlaced.wide();return true;}
        setTab(game,1);auto list=entries(game);
        for(int n=0;n<int(list.size());++n)if(taste::regionFor(list[n].id)==r){focus=n;scroll=int((n/2)*rowHeight(game));break;}
        note=msg::regionSeasoningPurchaseHint.wide();return true;
    }
    static float regionFit(int height){return std::min(1.f,std::max(.45f,(height-122.f)/(650-122.f)));}
    static PointF settingsPoint(float x,float y,int width,int height){const float fit=regionFit(height);return {(x-width*(1-fit)/2)/fit,(y-122*(1-fit))/fit};}
    static RectF gestureChoice(int index,int width){const float w=(width-94.f)/2;return {40+index*(w+14),505,w,36};}
    void paintBiasSettings(Graphics& g,const Game& game,int width){
        text(g,msg::nextBatchPreferenceTitle.wide(),38,183,width-76.f,19,0x51443A,true,31);
        text(g,msg::preferenceOddsExplanation.wide(),40,226,width-80.f,12,0x8C7A64,false,30);
        const float w=(width-80.f)/4;
        for(int n=0;n<4;++n){const float x=40+n*w;const bool selected=game.biasChance==biasRates[n];
            art::roundBox(g,selected?0xEEE5C9:0xFFFCF2,x,270,w-10,87,10);
            art::oval(g,biasColors[n],x+17,289,14,14);
            text(g,msg::percent.format(biasRates[n]),x+43,282,w-59,23,0x51443A,true,35);
            text(g,selected?msg::selected.wide():msg::choose.wide(),x+17,326,w-27,12,0x8C7A64,false,22);
        }
        std::wstring goal=game.preferredSlot>=0?taste::dishes[game.preferredSlot]:(game.favorite>=0?ingredient(game.favorite).name.c_str():(game.focusedRegion>=0?taste::names[game.focusedRegion]:msg::none.wide()));
        text(g,msg::currentPreference.format(goal),40,388,width-80.f,15,0x67563F,true,30);
        button(g,{40,433,225,34},msg::clearFavorite.wide());
        text(g,msg::preferenceTargetsHint.wide(),40,490,width-80.f,12,0x8C7A64,false,26);
        text(g,msg::preferenceCycleHint.wide(),40,523,width-80.f,11.5f,0x8C7A64,false,36);
        text(g,msg::availableTraysHint.wide(),40,565,width-80.f,11,0x8C7A64,false,23);
        art::roundBox(g,0xEEE6D4,16,611,width-32.f,32,8);
        text(g,note.empty()?msg::preferenceScopeHint.wide():note,26,618,width-190.f,11.5f,0x7F705A,false,23);
        button(g,{width-145.f,614,115,26},msg::resetTo80.wide());
    }
static std::vector<std::wstring> details(const plugins::PackInfo& p,int width){
        std::vector<std::wstring> lines;
        auto add=[&](std::wstring value){
            size_t n=std::max(18,(width-110)/13);
            while(!value.empty()){lines.push_back(value.substr(0,n));value.erase(0,n);}
        };
        add(json_min::wide(p.author.name+"   "+p.author.url));add(json_min::wide(p.key+"   "+p.license));
        add(json_min::wide(p.path.u8string()));add(json_min::wide(p.error));add(p.description);
        return lines;
    }
    void paintPlugins(Graphics& g,const Game& game,int width){
        auto& packs=game.registry->packs;
        button(g,{25,178,170,34},msg::pluginFolder.wide());button(g,{207,178,144,34},msg::pluginReload.wide());
        text(g,msg::pluginOrder.wide(),27,222,width-56.f,13);
        text(g,note,30,606,width-60.f,13,0x805436,false,40);
        if(packs.empty())return;
        packIndex=std::clamp(packIndex,0,int(packs.size())-1);
        auto& p=packs[packIndex];
        art::roundBox(g,0xFFFCF2,23,256,width-46.f,274,12);
        auto title=p.name.empty()?json_min::wide(p.path.filename().u8string()):p.name;
        text(g,title+L"   "+json_min::wide(p.version.str()),40,270,width-85.f,18,0x51443A,true);
        auto status=!p.error.empty()?msg::pluginFailed:p.shadowed?msg::pluginShadowed:p.core?msg::pluginRequired:p.enabled?msg::pluginEnabled:msg::pluginDisabled;
        text(g,std::wstring(p.builtin?msg::pluginBuiltin.wide():msg::pluginUser.wide())+L"   ·   "+status.wide(),40,303,width-80.f,14,p.error.empty()?0x527257:0xA44430);
        auto lines=details(p,width);int pages=std::max(1,(int(lines.size())+4)/5);detailPage%=pages;
        for(int i=0;i<5&&detailPage*5+i<int(lines.size());++i)text(g,lines[detailPage*5+i],40,334+i*23,width-85.f,12,0x51443A,false,23);
        if(pages>1)button(g,{width-178.f,448,130,27},msg::pluginMore.wide());
        if(!p.core&&!p.key.empty()&&!p.shadowed){
            button(g,{40,484,110,31},p.enabled?msg::pluginDisable.wide():msg::pluginEnable.wide());
            button(g,{162,484,150,31},msg::pluginLower.wide());button(g,{324,484,150,31},msg::pluginHigher.wide());
        }
        button(g,{25,548,115,32},msg::pluginPrevious.wide());text(g,msg::pluginPage.format(packIndex+1,packs.size()),163,554,180);
        button(g,{width-145.f,548,115,32},msg::pluginNext.wide());
    }
    bool clickPlugins(Game& game,float x,float y,int width){
        note.clear();auto& r=*game.registry;
        if(inside({25,178,170,34},x,y)){folderRequested=true;return false;}
        if(inside({207,178,144,34},x,y)){reloadRequested=true;return true;}
        int n=int(r.packs.size());if(!n)return false;
        packIndex=std::clamp(packIndex,0,n-1);
        if(inside({25,548,115,32},x,y)||inside({width-145.f,548,115,32},x,y)){packIndex=(packIndex+(x<150?n-1:1))%n;detailPage=0;return true;}
        if(inside({width-178.f,448,130,27},x,y)){++detailPage;return true;}
        auto& p=r.packs[packIndex];
        if(p.core||p.key.empty()||p.shadowed)return false;
        auto prefs=r.preferences;
        auto it=std::find_if(prefs.begin(),prefs.end(),[&](auto& v){return v.key==p.key;});
        if(it==prefs.end())return false;
        if(inside({40,484,110,31},x,y))it->enabled=!it->enabled;
        else{
            int dir=inside({162,484,150,31},x,y)?-1:inside({324,484,150,31},x,y)?1:0;
            if(!dir)return false;
            int j=packIndex+dir;
            while(j>=0&&j<n&&(r.packs[j].core||r.packs[j].shadowed||r.packs[j].key.empty()))j+=dir;
            if(j<0||j>=n)return false;
            auto other=std::find_if(prefs.begin(),prefs.end(),[&](auto& v){return v.key==r.packs[j].key;});
            if(other==prefs.end())return false;
            std::iter_swap(it,other);packIndex=j;
        }
        pending=std::move(prefs);reloadRequested=true;return true;
    }

    void paintSettings(Graphics& g,const Game& game,int width,int height){
        const float fit=regionFit(height);const art::ScopedGraphicsState state(g);
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        const auto& input=game.controls;
        button(g,{25,130,135,30},msg::controls.wide(),settingsPage==0);
        button(g,{172,130,135,30},msg::favoriteOdds.wide(),settingsPage==1);
        button(g,{319,130,135,30},msg::pluginsTab.wide(),settingsPage==2);
        if(settingsPage==2){paintPlugins(g,game,width);return;}
        if(settingsPage==1){paintBiasSettings(g,game,width);return;}
        art::roundBox(g,0xFFFCF2,22,170,width-44.f,143,11);
        text(g,msg::howToToss.wide(),38,181,190,15,0x51443A,true,25);
        button(g,{40,215,190,33},msg::mouse.wide(),input.toss==TossControl::mouse);
        button(g,{242,215,190,33},msg::keyboard.wide(),input.toss==TossControl::keyboard);
        button(g,{444,215,270,33},msg::mouseAndKeyboard.wide(),input.toss==TossControl::both);
        text(g,msg::tossKeyLabel.format(keycode::label(input.key)),40,263,285,14,0x67563F,true,28);
        button(g,{334,258,246,33},capturingKey?msg::waitingForKey.wide():msg::setTossKey.wide(),capturingKey);
        text(g,msg::keyboardTossInstructions.wide(),40,291,width-80.f,10.5f,0x8C7A64,false,20);
        art::roundBox(g,0xFFFCF2,22,327,width-44.f,112,11);
        text(g,msg::clickToAddIngredients.wide(),38,338,width-76.f,15,0x51443A,true,25);
        const float cell=(width-100.f)/3;
        for(int n=0;n<3;++n){const float x=42+n*cell;const bool checked=(input.mouseAdd&(1u<<n))!=0;
            art::roundBox(g,checked?0x75815D:0xEAE5D8,x,374,21,21,4);
            if(checked){art::line(g,0xFFFEF5,2,x+4,384,x+9,389);art::line(g,0xFFFEF5,2,x+9,389,x+17,379);}
            const wchar_t* names[]={msg::leftButton.wide(),msg::rightButton.wide(),msg::middleButton.wide()};text(g,names[n],x+31,373,cell-40,14,0x67563F,false,26);
        }
        text(g,msg::mouseSeasoningInstructions.wide(),40,407,width-80.f,11,0x8C7A64,false,22);
        art::roundBox(g,0xFFFCF2,22,453,width-44.f,131,11);
        text(g,msg::mouseTossGesture.wide(),38,465,260,15,0x51443A,true,25);
        button(g,gestureChoice(0,width),msg::steadyBackAndForth.wide(),input.gesture==MouseGesture::uniform);
        button(g,gestureChoice(1,width),msg::slowPushQuickPull.wide(),input.gesture==MouseGesture::slowFast);
        text(g,msg::mouseGestureInstructions.wide(),40,554,width-80.f,11,0x8C7A64,false,24);
        art::roundBox(g,0xEEE6D4,16,611,width-32.f,32,8);
        text(g,note.empty()?msg::testTossInstructions.wide():note,26,618,width-190.f,11.5f,0x7F705A,false,23);
        button(g,{width-145.f,614,115,26},msg::useDefaults.wide());
    }
    void paintRegions(Graphics& g,const Game& game,int width,int height){
        const float fit=regionFit(height);const art::ScopedGraphicsState state(g);
        if(fit<1){g.TranslateTransform(width*(1-fit)/2,122*(1-fit));g.ScaleTransform(fit,fit);}
        paintRegionCanvas(g,game,width,fit<1?650:height);
    }
    void paintRegionCanvas(Graphics& g,const Game& game,int width,int height){
        const int r=game.regionPage,n=game.regionDone(r);const float nav=(width-40.f)/5;
        for(int region=0;region<5;++region){
            const float x=20+region*nav;const bool active=game.regionDisplayed(region);
            art::roundBox(g,r==region?0x766043:0xE9DFC9,x,128,nav-6,41,7);
            text(g,taste::shortNames[region].wide(),x+10,130,nav-20,13,r==region?0xFFFAEE:0x51443A,r==region,21);
            art::oval(g,active?0x98AD70:0xBEB6A4,x+11,155,5,5);
            text(g,active?msg::readyToCook.wide():msg::noTraysOut.wide(),x+22,150,nav-30,10,r==region?0xEFE5CF:0x8C7A64,false,17);
        }
        text(g,taste::names[r].wide(),23,178,width-250.f,18,0x51442F,true,26);
        text(g,msg::cookbookProgress.format(std::count_if(game.regionServings.begin(),game.regionServings.end(),[](int x){return x>0;})),width-200.f,177,180,12,0x8C7A64);
        const float progressWidth=std::max(70.f,width-338.f);
        art::roundBox(g,0xDED9C5,24,210,progressWidth,10,5);
        if(n)art::roundBox(g,0x8AA26A,24,210,std::max(5.f,progressWidth*n/7),10,5);
        text(g,msg::regionalCompletion.format(n, n*100/7),progressWidth+33,203,100,13,0x728154,true,25);
        const bool claimed=(game.claimedRegionRewards&(1u<<r))!=0;
        button(g,{width-224.f,204,204,29},claimed?msg::giftAlreadyClaimed.wide():(n==7?msg::claimGift.wide():msg::regionalGiftRequirement.wide()),n==7,!claimed);
        text(g,taste::giftNames[r].wide(),width-224.f,235,204,10.5f,0x8C7A64,false,20);
        button(g,{22,237,137,31},game.focusedRegion==r?msg::stopFocusing.wide():msg::focusThisRegion.wide(),game.focusedRegion==r);
        if(!game.regionDisplayed(r))button(g,{169,237,220,31},game.ownsRegionIngredient(r)?msg::setOutLocalSeasonings.wide():msg::shopLocalSeasonings.wide());
        std::wstring tickets;for(int i=0;i<ingredientCount();++i)if(taste::regionFor(i)==r){if(!tickets.empty())tickets+=msg::ingredientSeparator.wide();tickets+=ingredient(i).name;}
        text(g,msg::regionalIngredients.format(tickets),24,275,width-48.f,11.5f,0x8C7A64,false,20);
        for(int s=0;s<7;++s){
            const int id=r*7+s;const bool unlocked=game.regionServings[id]>0;
            const bool preferred=game.preferredSlot==id;const auto box=slotBox(s,width,height);
            art::roundBox(g,unlocked?(preferred?0xF1E7C9:0xFFFCF2):0xDAD8D0,box.X,box.Y,box.Width,box.Height,9);
            if(preferred){Pen border(art::rgb(biasColor(game.biasChance)),1.8f);g.DrawRectangle(&border,box.X+2,box.Y+2,box.Width-4,box.Height-4);}
            const auto p=slotCenter(s,width,height);const float zoom=s>=5?.96f:(s==4?.76f:.69f);
            {
                const art::ScopedGraphicsState iconState(g);
                g.TranslateTransform(p.X,p.Y);g.ScaleTransform(zoom,zoom);
                if(unlocked){const auto visual=taste::iconAmounts(id,game.regionFirst[id]);art::servedDish(g,&visual,nullptr,game.regionStaples[id],36);}
                else{
                    art::image(g,game.registry->prop(plugins::Prop::locked),255,100);
                }
            }
            const float cell=s>=5?width*.30f:(width-48.f)/5-7;
            const float labelY=p.Y+(s>=5?36:28);
            text(g,unlocked?taste::dishes[id]:msg::locked.wide(),box.X+8,labelY,cell-16,unlocked?12.5f:12.f,unlocked?0x574735:0x807D72,true,20);
            const std::wstring detail=unlocked?msg::servingCount.format(game.regionServings[id]):(r==0?taste::starterHints[s]:taste::flavorHints[s]).wide();
            text(g,detail,box.X+8,labelY+21,cell-16,10.5f,unlocked?0x75815D:0x8B877A,false,26);
            const auto target=slotPreference(s,width,height);
            art::roundBox(g,unlocked?(preferred?0x766043:0xEEE6D6):(preferred?0xBAB6A8:0xC9C6BC),target.X,target.Y,target.Width,target.Height,5);
            text(g,preferred?msg::preferenceRate.format(game.biasChance):msg::favorDish.wide(),target.X+8,target.Y+3,target.Width-15,10.5f,preferred && unlocked?0xFFF8E7:0x665D4D,preferred,21);
        }
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        std::wstring status=note.empty()?msg::regionalRecipeDiscoveryHint.wide():note;
        if(note.empty() && game.preferredSlot>=0)status=msg::nextTrayPreference.format(taste::dishes[game.preferredSlot], game.biasChance);
        text(g,status,26,height-32.f,width-200.f,11.5f,0x7F705A,false,24);
        button(g,{width-169.f,height-35.f,34,25},msg::previousPage.wide());text(g,msg::regionPageNumber.format(r+1),width-126.f,height-32.f,49,12,0x74654D,true,23);
        button(g,{width-66.f,height-35.f,34,25},msg::nextPage.wide());
    }
    void icon(Graphics& g,const Game& game,const art::TrayLayout& layout,Entry entry,RectF bounds) const{
        const art::ScopedGraphicsState clip(g);
        g.SetClip(bounds,CombineModeIntersect);
        const float cx=bounds.X+bounds.Width/2,cy=bounds.Y+bounds.Height/2;
        if(entry.kind==Kind::staple){
            auto& a=staple(entry.id).icon;g.TranslateTransform(cx,cy);
            if(a.svg){float scale=std::min(70.f/a.box[2],65.f/a.box[3]);g.ScaleTransform(scale,scale);g.TranslateTransform(-a.box[0]-a.box[2]/2,-a.box[1]-a.box[3]/2);}
            art::image(g,a,255,64,58);
        }else if(entry.kind==Kind::item && game.kitchenTab!=3){
            const auto& p=layout.trays[entry.id];g.TranslateTransform(cx,cy-5);
            const float zoom=1.55f/p.scale;g.ScaleTransform(zoom,zoom);g.TranslateTransform(-p.center.x,-p.center.y-4);
            art::tray(g,p,entry.id,game.biasedIngredient(entry.id),true,0,game.biasChance);
        }else{
            auto k=shelfFor(wardrobe);auto h=handle(game,entry);auto& r=*game.registry;
            g.TranslateTransform(cx,cy);
            if(k==plugins::Kind::wok){
                auto& appearance=r[h];kitchen::Motion neutral;art::Bowl bowl(neutral,appearance);g.ScaleTransform(.52f,.52f);g.TranslateTransform(-190,-232);
                art::wokInterior(g,bowl,appearance);art::wokFront(g,bowl,appearance);
            }else if(k==plugins::Kind::spatula){g.TranslateTransform(26,-20);art::spatula(g,r[h]);}
            else{
                auto& body=r[k==plugins::Kind::character?h:game.inventory.slot(plugins::Kind::character)];
                kitchen::Motion neutral;art::HeadSurface head(neutral,body.rig?*body.rig:character::active());GraphicsPath face;head.outline(face);
                g.ScaleTransform(.32f,.32f);g.TranslateTransform(-191,-120);
                art::dressedCat(g,body,k==plugins::Kind::hat&&h!=plugins::invalid?&r[h]:nullptr,false,head,face);
            }
        }
    }
    void paint(Graphics& g, const Game& game, int width, int height) {
        constrain(game, height);
        paintHeader(g, game, width);
        if (game.kitchenTab == 4) {
            paintRegions(g, game, width, height);
            return;
        }
        if (game.kitchenTab == 5) {
            paintSettings(g, game, width, height);
            return;
        }
        paintFilters(g, game, width);
        const auto items = entries(game);
        paintCards(g, game, width, height, items);
        paintFooter(g, game, width, height, items.size());
    }
private:
    void paintHeader(Graphics& g, const Game& game, int width) const {
        g.Clear(art::rgb(0xF7F1E3));g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        text(g,msg::kitchenTitle.wide(),22,15,200,28,0x42382F,true,42);
        text(g,msg::kitchenSubtitle.wide(),24,53,width-240.f,12,0x8C7A64,false,20);
        art::roundBox(g,0xEEE0B7,width-205.f,22,183,35,11);
        text(g,msg::coinCount.format(game.coins),width-193.f,29,164,15,0x75572C,true);
        const float tabWidth=(width-40.f)/6;
        for(int i=0;i<6;++i){
            std::wstring label=tabs[i].wide();
            if(i==4){
                const auto unlocked=std::count_if(game.regionServings.begin(),game.regionServings.end(),[](int n){return n>0;});
                label=msg::cookbookTabProgress.format(label,unlocked);
            }
            button(g,{20+i*tabWidth,80,tabWidth-6,36},label,i==game.kitchenTab);
        }
    }
    void paintFilters(Graphics& g, const Game& game, int width) const {
        if(game.kitchenTab==0){
            constexpr i18n::Message labels[]={msg::oneAtATimeInOrder,msg::oneAtATimeAtRandom,msg::mixTogether};
            const float w=(width-40.f)/3;
            for(int i=0;i<3;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),i==int(game.stapleMode));
            text(g,msg::baseSelectionInstructions.wide(),22,174,width-44.f,12,0x8C7A64,false,20);
        }else if(game.kitchenTab==1){
            text(g,msg::traySelectionInstructions.wide(),22,140,width-44.f,13,0x8C7A64);
        }else if(game.kitchenTab==2){
            constexpr i18n::Message labels[]={msg::all,msg::everydayStaples,msg::meatSeafood,msg::specialties};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),foodGroup==i-1);
            text(g,msg::searchIngredients.wide(),22,185,83,13,0x67563F,true,24);
            const auto box=searchBox(width);art::roundBox(g,0xFFFCF2,box.X,box.Y,box.Width,box.Height,7);
            text(g,foodSearch.empty()?msg::ingredientSearchExamples.wide():foodSearch,box.X+8,185,box.Width-16,13,foodSearch.empty()?0xA2957F:0x51443A,false,23);
            button(g,clearSearchBox(width),msg::clear.wide());
        }else if(game.kitchenTab==3){
            constexpr i18n::Message labels[]={msg::cats,msg::hats,msg::woks,msg::spatulas};const float w=(width-40.f)/4;
            for(int i=0;i<4;++i)button(g,{20+i*w,130,w-8,36},labels[i].wide(),wardrobe==i);
        }
    }
    void paintCards(Graphics& g, const Game& game, int width, int height, const std::vector<Entry>& items) const {
        const art::TrayLayout layout(game);
        const art::ScopedGraphicsState content(g);
        g.SetClip(RectF(16,top(game)-1,width-32.f,height-48-top(game)+1));
        if(game.kitchenTab==2 && items.empty())text(g,msg::ingredientSearchEmpty.wide(),30,top(game)+35,width-60.f,15,0x8C7A64,false,35);
        for(int i=0;i<int(items.size());++i){
            auto r=card(game,i,width);if(r.Y+r.Height<top(game) || r.Y>height-48)continue;
            const auto e=items[i];bool on=false,owned=true;std::wstring name,description;
            if(e.kind==Kind::staple){on=game.selectedStaples.contains(e.id);owned=game.ownsStaple(e.id);name=staple(e.id).name;description=staple(e.id).description;}
            else if(e.kind==Kind::base){on=baseOn(game,e.id);name=e.id==1?baseName(1):(*game.registry)[handle(game,e)].name;description=msg::defaultAppearanceDescription.wide();}
            else{auto h=handle(game,e);const auto& d=(*game.registry)[h];on=game.inventory.wearing(h);owned=game.inventory.owned[h];name=d.name;description=d.description;
                if(d.kind==plugins::Kind::wok)description=msg::wokTierDetails.format(d.tier+1,game.panTier(),capacityText(game));
                if(d.kind==plugins::Kind::spatula)description=msg::spatulaTierDetails.format(d.tier+1,game.spatulaTier(),game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0),game.spatulaTier()==3?5:(game.spatulaTier()==2?3:0),(game.spatulaTier()-1)*15);
            }
            if(e.kind==Kind::base && e.id==2)description=msg::baseEquipmentTier.format(game.panTier());
            if(e.kind==Kind::base && e.id==3)description=msg::baseEquipmentTier.format(game.spatulaTier());
            art::roundBox(g,on?0xE7EACF:0xFFFCF2,r.X,r.Y,r.Width,r.Height,11);
            if(i==focus){Pen border(art::rgb(0xC9BB9B),1);g.DrawRectangle(&border,r.X+1,r.Y+1,r.Width-2,r.Height-2);}
            {
                art::roundBox(g,on?0x75815D:0xEAE5D8,r.X+12,r.Y+14,20,20,4);
                if(on){art::line(g,0xFFFEF5,2.1f,r.X+17,r.Y+24,r.X+21,r.Y+28);art::line(g,0xFFFEF5,2.1f,r.X+21,r.Y+28,r.X+28,r.Y+19);}
            }
            icon(g,game,layout,e,{r.X+29,r.Y+24,88,r.Height-28});
            text(g,name,r.X+123,r.Y+12,r.Width-143,16,0x483E32,true,25);
            text(g,description,r.X+123,r.Y+41,r.Width-140,11.5f,0x8B7A63,false,34);
            if(e.kind==Kind::staple && !owned){
                button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},msg::unlockPrice.format(staple(e.id).price),false,game.coins>=staple(e.id).price);
            }else if(e.kind==Kind::item){
                const auto& d=(*game.registry)[handle(game,e)];
                if(!owned && d.giftRegion>=0){const int source=d.giftRegion;text(g,msg::regionUnlockCondition.format(taste::shortNames[source]),r.X+123,r.Y+r.Height-32,r.Width-137,11,0xA39785);}
                else if(!owned)button(g,{r.X+r.Width-122,r.Y+r.Height-34,110,27},msg::buyPrice.format(d.price),false,game.coins>=d.price);
                else text(g,on?(d.kind==plugins::Kind::ingredient?msg::onTheCounter.wide():msg::equipped.wide()):msg::owned.wide(),r.X+123,r.Y+r.Height-30,160,12,on?0x728154:0xA2957F);
                if(game.kitchenTab!=3 && owned){
                    const bool biased=game.biasedIngredient(e.id);art::oval(g,biased?biasColor(game.biasChance):0xC1B8A6,r.X+r.Width-26,r.Y+17,10,10);
                    if(biased)text(g,msg::percent.format(game.biasChance),r.X+r.Width-67,r.Y+12,40,11,0x8C7A64,true,23);
                }
            }else text(g,e.kind==Kind::staple?(on?msg::baseSelected.wide():msg::unselected.wide()):(on?msg::inUse.wide():msg::availableByDefault.wide()),r.X+123,r.Y+r.Height-30,170,12,on?0x728154:0xA2957F);
        }
    }
    void paintFooter(Graphics& g, const Game& game, int width, int height, std::size_t itemCount) const {
        art::roundBox(g,0xEEE6D4,16,height-39.f,width-32.f,32,8);
        std::wstring footer=note;
        if(footer.empty()){
            if(game.kitchenTab==0)footer=msg::currentAndSelectedStaples.format(stapleText(game.potStaples), stapleText(game.selectedStaples));
            else if(game.kitchenTab==2)footer=msg::searchResultCount.format(itemCount);
            else if(game.kitchenTab==4)footer=msg::activePreferenceHint.wide();
            else if(game.kitchenTab==3 && wardrobe==2)footer=msg::permanentWokStats.format(game.panTier(),capacityText(game),heavyRewardCoins[game.panTier()]);
            else if(game.kitchenTab==3 && wardrobe==3)footer=msg::permanentSpatulaStats.format(game.spatulaTier(), game.spatulaTier()==3?35:(game.spatulaTier()==2?20:0), (game.spatulaTier()-1)*15);
            else footer=msg::purchaseAndPlacementHint.wide();
        }
        art::TrayLayout layout(game);bool pages=layout.pages>1&&(game.kitchenTab==1||game.kitchenTab==2);
        text(g,footer,26,height-32.f,width-(pages?230.f:52.f),11.5f,0x7F705A,false,24);
        if(pages)button(g,{width-200.f,height-39.f,181,32},msg::trayPage.format(layout.page+1,layout.pages));
    }
public:
    bool activate(Game& game,Entry e,bool star=false){
        note.clear();
        if(e.kind==Kind::staple){
            if(!game.ownsStaple(e.id)){
                if(!game.buyStaple(e.id)){note=msg::insufficientCoinsForBase.wide();return false;}
                note=msg::baseUnlocked.wide();return true;
            }
            if(!game.toggleStaple(e.id)){note=msg::lastBaseRequired.wide();return false;}
            note=msg::baseSelectionSaved.wide();return true;
        }
        if(e.kind==Kind::base){
            game.inventory.reset(shelfFor(e.id));
            game.dirty=true;return true;
        }
        if(star){
            if(!game.prefer(e.id)){note=msg::placeTrayBeforeFavoring.wide();return false;}
            return true;
        }
        auto h=handle(game,e);const int source=(*game.registry)[h].giftRegion;
        if(source>=0&&!game.inventory.owned[h]){setTab(game,4);game.regionPage=source;note=msg::regionalGiftHint.wide();return true;}
        if(!game.select(h)){note=msg::insufficientCoinsForItem.wide();return false;}
        return true;
    }
    bool click(Game& game,float x,float y,int width,int height){
        const float tabWidth=(width-40.f)/6;
        if(y>=80 && y<116 && x>=20 && x<width-20){setTab(game,int((x-20)/tabWidth));return true;}
        if((game.kitchenTab==1||game.kitchenTab==2)&&inside({width-200.f,height-39.f,181,32},x,y)){
            art::TrayLayout layout(game);if(layout.pages>1){game.trayPage=(layout.page+1)%layout.pages;game.dirty=true;return true;}
        }
        if(game.kitchenTab==5){
            const auto p=settingsPoint(x,y,width,height);x=p.X;y=p.Y;
            if(inside({25,130,135,30},x,y) || inside({172,130,135,30},x,y)){settingsPage=x<170?0:1;capturingKey=false;note.clear();return false;}
            if(inside({319,130,135,30},x,y)){settingsPage=2;capturingKey=false;note.clear();return false;}
            if(settingsPage==2)return clickPlugins(game,x,y,width);
            if(settingsPage==1){
                const float w=(width-80.f)/4;
                for(int n=0;n<4;++n)if(inside({40+n*w,270,w-10,87},x,y)){game.setBiasChance(biasRates[n]);note=msg::preferenceRateSet.format(game.biasChance);return true;}
                if(inside({40,433,225,34},x,y)){game.clearBias();note=msg::favoriteCleared.wide();return true;}
                if(inside({width-145.f,614,115,26},x,y)){game.setBiasChance(80);note=msg::favoriteOddsResetTo80.wide();return true;}
                return false;
            }
            if(inside({40,215,190,33},x,y)){game.controls.toss=TossControl::mouse;capturingKey=false;game.dirty=true;note=msg::mouseTossingIsOn.wide();return true;}
            if(inside({242,215,190,33},x,y)){game.controls.toss=TossControl::keyboard;capturingKey=false;game.dirty=true;note=msg::keyboardTossEnabled.format(keycode::label(game.controls.key));return true;}
            if(inside({444,215,270,33},x,y)){game.controls.toss=TossControl::both;capturingKey=false;game.dirty=true;note=msg::dualTossEnabled.format(keycode::label(game.controls.key));return true;}
            if(inside({334,258,246,33},x,y)){capturingKey=true;note=msg::chooseTossKey.wide();return false;}
            for(int n=0;n<2;++n)if(inside(gestureChoice(n,width),x,y)){game.controls.gesture=n==0?MouseGesture::uniform:MouseGesture::slowFast;capturingKey=false;game.dirty=true;note=n==0?msg::uniformGestureSelected.wide():msg::slowPushGestureSelected.wide();return true;}
            for(int n=0;n<3;++n)if(inside({42+n*(width-100.f)/3,367,(width-100.f)/3-10,39},x,y)){game.controls.mouseAdd^=1u<<n;game.dirty=true;note=msg::ingredientMouseButtonsSaved.wide();return true;}
            if(inside({width-145.f,614,115,26},x,y)){game.controls={};capturingKey=false;game.dirty=true;note=msg::defaultControlsRestored.wide();return true;}
            return false;
        }
        if(game.kitchenTab==4){
            const float fit=regionFit(height);
            if(fit<1){x=(x-width*(1-fit)/2)/fit;y=(y-122*(1-fit))/fit;height=650;}
            for(int s=0;s<7;++s)if(inside(slotPreference(s,width,height),x,y)){const int id=game.regionPage*7+s;game.preferDish(id);note=game.preferredSlot>=0?msg::dishPreferenceSet.format(taste::dishes[id], game.biasChance):msg::dishFavoriteCleared.wide();return true;}
            if(y>=128 && y<169 && x>=20 && x<width-20){game.regionPage=std::clamp(int((x-20)/((width-40.f)/5)),0,4);game.dirty=true;note.clear();return true;}
            const int r=game.regionPage;
            if(inside({22,237,137,31},x,y)){game.focusRegion(r);note=game.focusedRegion==r?msg::regionFocusEnabled.wide():msg::regionFocusCleared.wide();return true;}
            if(!game.regionDisplayed(r) && inside({169,237,220,31},x,y))return guideRegion(game,r);
            if(inside({width-224.f,204,204,29},x,y)){if(game.claimRegion(r)){note=msg::regionGiftClaimed.format(taste::giftNames[r]);return true;}return false;}
            if(inside({width-169.f,height-35.f,34,25},x,y)){flipRegion(game,-1);return true;}
            if(inside({width-66.f,height-35.f,34,25},x,y)){flipRegion(game,1);return true;}
            return false;
        }
        if(y>=130 && y<166 && x>=20 && x<width-20){
            if(game.kitchenTab==0){game.setMode(StapleMode(std::clamp(int((x-20)/((width-40.f)/3)),0,2)));note=msg::cookingModeSaved.wide();return true;}
            int count=game.kitchenTab==4?8:4,index=std::clamp(int((x-20)/((width-40.f)/count)),0,count-1);
            if(game.kitchenTab==2)foodGroup=index-1;
            else if(game.kitchenTab==3)wardrobe=index;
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
            if(e.kind==Kind::item && (*game.registry)[handle(game,e)].giftRegion<0 && !game.inventory.owned[handle(game,e)] &&
               !inside({r.X+r.Width-122,r.Y+r.Height-34,110,27},x,y))return false;
            return activate(game,e,e.kind==Kind::item && game.kitchenTab!=3 && x>r.X+r.Width-44 && y<r.Y+38);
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
