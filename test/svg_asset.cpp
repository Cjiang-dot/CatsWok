#include "core/svg_source.h"
#include "catswok_characters.inc"
#include <cstdio>
#include <iterator>

int main(){
    using namespace svg_asset;
    const auto* steel=compiled::find("utensils/steel-spatula");
    if(!steel)return 1;
    const auto* layers=steel->layers;
    if(steel->count!=7 || layers[0].width!=7 || layers[0].stroke!=0x181719 ||
       layers[4].fill!=0xC8D2D0 || layers[4].commands[1].op!=Op::cubic ||
       layers[4].commands[layers[4].count-1].op!=Op::close || layers[6].width!=2)return 1;
    std::size_t ingredients=0;
    for(const auto& a:compiled::assets){
        if(a.name.substr(0,12)=="ingredients/")++ingredients;
        if(!a.count)return 2;
    }
    if(ingredients!=33 || !character::compiled::find("black-cat") ||
       !compiled::find("accessories/recovery-cone") || !compiled::find("woks/aged") ||
       !compiled::find("serving/foam-box") || !compiled::find("staples/wide-noodle") ||
       !compiled::find("effects/receipt-sparkle"))return 2;
    auto sample=[](const std::string& children){
        return "<svg xmlns='http://www.w3.org/2000/svg' viewBox='-2 -2 8 8'>"+children+"</svg>";
    };
    auto path=[&](const char* data,const char* extra=""){
        return sample("<path d='"+std::string(data)+"' fill='none' stroke='#123ABC' stroke-width='2.1'"
            " stroke-linecap='round' stroke-linejoin='round' "+extra+"/>");
    };
    const auto parsed=svg_source::parse(path("M -1,2 C 0 1 2 3 4 5"));
    if(parsed.layers.size()!=1 || parsed.layers[0].commands[1].p[4]!=4 ||
       parsed.layers[0].stroke!=0x123ABC || parsed.viewBox[2]!=8)return 2;
    const auto ellipse=svg_source::parse(sample("<ellipse cx='-1' cy='2' rx='3' ry='4' fill='#224466' fill-opacity='.85'/>"));
    if(ellipse.layers.size()!=1 || ellipse.layers[0].ellipse[2]!=3 || ellipse.layers[0].fillOpacity!=.85f)return 2;
    const auto* black=character::compiled::find("black-cat");
    const auto* coat=black->paints[character::armFillL];
    const auto* grain=compiled::find("staples/wok-rice");
    const auto* handle=compiled::find("woks/handle");
    const auto* aged=compiled::find("woks/aged");
    if(!coat || coat->count!=1 || !grain || grain->count!=2 || !handle || handle->count!=7 || !aged || aged->count!=7)return 2;
    if(!aged->layers[5].miterJoin || coat->layers[0].fillFor(false)!=0x1C181E ||
       coat->layers[0].fillFor(true)!=0xF3E7D6 || grain->layers[1].strokeFor(true)!=0xFFF2D4 ||
       handle->layers[5].strokeFor(true)!=0xAC9C89 || handle->layers[6].ellipse[2]<=0 ||
       handle->layers[6].fillFor(true)!=handle->layers[6].fill)return 2;
    auto rejects=[](const std::string& svg){
        try{(void)svg_source::parse(svg);return false;}
        catch(const std::runtime_error&){return true;}
    };
    if(!rejects(path("M 0 0 A 1 1 0 0 0 5 5")) ||
       !rejects(path("M 0 0 L 2 2","data-catswok-alt-fill='#123456'")) ||
       !rejects(path("M 0 0 L 2 2","data-catswok-alt-stroke='blue'")) ||
       !rejects(path("M 0 0 L 2 2","data-catswok-alt-stroke='none'")) ||
       !rejects(path("M 0 0 L 2 2"," transform='rotate(3)'")) ||
       !rejects(path("M 0 0 L 1e99 1")) ||
       !rejects(path("M 0 0 L 2 2 Z L 3 3")) ||
       !rejects(sample("<ellipse rx='0' ry='2' fill='#123456'/>")) ||
       !rejects(sample("<ellipse rx='1' ry='2' fill='#123456' fill-opacity='1.01'/>")) ||
       !rejects(sample("<image href='https://invalid.example/asset.svg'/>")) ||
       !rejects(sample("<path d='M 0 0 L 1 1' fill='#000000' stroke='none'/>")))return 3;
    std::puts("Compiled SVG layers, geometry, colors and unsupported-input rejection passed.");
}
