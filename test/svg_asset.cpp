#include "core/svg_source.h"
#include "catswok_steel_spatula.inc"
#include <cstdio>
#include <iterator>

int main(){
    using namespace svg_asset;
    const auto& layers=steel_spatula::layers;
    if(std::size(layers)!=7 || layers[0].width!=7 || layers[0].stroke!=0x181719 ||
       layers[4].fill!=0xC8D2D0 || layers[4].commands[1].op!=Op::cubic ||
       layers[4].commands[layers[4].count-1].op!=Op::close || layers[6].width!=2)return 1;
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
    auto rejects=[](const std::string& svg){
        try{(void)svg_source::parse(svg);return false;}
        catch(const std::runtime_error&){return true;}
    };
    if(!rejects(path("M 0 0 A 1 1 0 0 0 5 5")) ||
       !rejects(path("M 0 0 L 2 2"," transform='rotate(3)'")) ||
       !rejects(path("M 0 0 L 1e99 1")) ||
       !rejects(path("M 0 0 L 2 2 Z L 3 3")) ||
       !rejects(sample("<image href='https://invalid.example/asset.svg'/>")) ||
       !rejects(sample("<path d='M 0 0 L 1 1' fill='#000000' stroke='none'/>")))return 3;
    std::puts("Compiled SVG layers, geometry, colors and unsupported-input rejection passed.");
}
