#pragma once
#include "svg_asset.h"
#include <cmath>
#include <iomanip>
#include <locale>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <stdexcept>
#include <string_view>
#include <vector>

// Build-only profile for project-owned, flat SVG illustrations. Reject
// unsupported markup rather than letting the game render an incomplete asset.
namespace svg_source {
using svg_asset::Command;
using svg_asset::Op;
struct Layer {
    std::vector<Command> commands;
    unsigned fill=svg_asset::none,stroke=svg_asset::none;
    float width=0,fillOpacity=1,strokeOpacity=1;
    bool fixedAlpha=false;
    std::array<float,4> ellipse{};
    unsigned alternateFill=svg_asset::none,alternateStroke=svg_asset::none;
    bool miterJoin=false;
};
struct Image { std::array<float,4> viewBox{}; std::vector<Layer> layers; };
struct Cursor {
    std::string_view text;
    std::size_t at=0;
    char peek() const { return at<text.size()?text[at]:'\0'; }
    bool end() const { return at==text.size(); }
    bool take(std::string_view value){
        if(text.substr(at,value.size())!=value)return false;
        at+=value.size();return true;
    }
    void require(std::string_view next){
        if(!take(next))fail("expected "+std::string(next));
    }
    [[noreturn]] void fail(const std::string& why) const {
        throw std::runtime_error(why+" near byte "+std::to_string(at));
    }
    static bool space(char c){return c==' ' || c=='\t' || c=='\r' || c=='\n';}
    static bool letter(char c){return (c>='A' && c<='Z') || (c>='a' && c<='z');}
    static bool digit(char c){return c>='0' && c<='9';}
    void ws(){while(space(peek()))++at;}
    float number(){
        ws();
        const auto first=at;
        if(peek()=='+' || peek()=='-')++at;
        const auto integral=at;
        while(digit(peek()))++at;
        bool digits=at>integral;
        if(take(".")){
            const auto fraction=at;
            while(digit(peek()))++at;
            digits|=at>fraction;
        }
        if(!digits)fail("expected number");
        if(peek()=='e' || peek()=='E'){
            ++at;
            if(peek()=='+' || peek()=='-')++at;
            const auto exponent=at;
            while(digit(peek()))++at;
            if(at==exponent)fail("invalid exponent");
        }
        std::istringstream input(std::string(text.substr(first,at-first)));
        input.imbue(std::locale::classic());
        float result=0;
        if(!(input>>result) || !std::isfinite(result) || std::abs(result)>100000.f)
            fail("invalid coordinate");
        return result;
    }
    using Attrs=std::map<std::string,std::string>;
    Attrs attributes(std::string_view terminator){
        Attrs attributes;
        for(;;){
            const auto begin=at;ws();
            if(take(terminator))return attributes;
            if(begin==at || !letter(peek()))fail("expected attribute or tag end");
            const auto keyStart=at;
            while(letter(peek()) || digit(peek()) || peek()=='-')++at;
            const std::string key(text.substr(keyStart,at-keyStart));
            ws();require("=");ws();
            const auto quote=peek();
            if(quote!='"' && quote!='\'')fail("expected quoted attribute");
            const auto valueStart=++at;
            while(!end() && peek()!=quote){
                if(peek()=='<' || peek()=='&')fail("XML markup or entities in attribute");
                ++at;
            }
            if(end())fail("unterminated attribute");
            if(!attributes.emplace(key,text.substr(valueStart,at-valueStart)).second)
                fail("repeated attribute "+key);
            ++at;
        }
    }
};

inline std::string attr(Cursor::Attrs& values,const char* key){
    auto pos=values.find(key);
    if(pos==values.end())throw std::runtime_error(std::string("missing SVG attribute ")+key);
    auto value=std::move(pos->second);
    values.erase(pos);
    return value;
}
inline float scalar(Cursor::Attrs& values,const char* key,float fallback){
    if(!values.count(key))return fallback;
    const auto raw=attr(values,key);
    Cursor cursor{raw};
    const auto n=cursor.number();cursor.ws();
    if(!cursor.end())cursor.fail("expected one SVG number");
    return n;
}
inline void noOtherAttributes(const Cursor::Attrs& values){
    if(!values.empty())throw std::runtime_error("unsupported SVG attribute "+values.begin()->first);
}
inline unsigned color(std::string_view value){
    if(value=="none")return svg_asset::none;
    if(value.size()!=7 || value.front()!='#')throw std::runtime_error("use #RRGGBB or none for SVG paint");
    unsigned result=0;
    for(auto c:value.substr(1)){
        int n=Cursor::digit(c)?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;
        if(n<0)throw std::runtime_error("invalid SVG paint");
        result=(result<<4)|unsigned(n);
    }
    return result;
}
inline Image parse(std::string_view input){
    Cursor xml{input};
    xml.ws();xml.require("<svg");
    auto root=xml.attributes(">");
    if(attr(root,"xmlns")!="http://www.w3.org/2000/svg")xml.fail("expected SVG namespace");
    const auto box=attr(root,"viewBox");
    noOtherAttributes(root);
    Image image;
    Cursor view{box};
    for(auto& n:image.viewBox)n=view.number();
    view.ws();
    if(!view.end() || image.viewBox[2]<=0 || image.viewBox[3]<=0)view.fail("invalid viewBox");

    for(;;){
        xml.ws();
        if(xml.take("</svg>"))break;
        const bool ellipse=xml.take("<ellipse");
        if(!ellipse)xml.require("<path");
        auto values=xml.attributes("/>");
        Layer layer;
        layer.fill=color(attr(values,"fill"));
        layer.stroke=values.count("stroke")?color(attr(values,"stroke")):svg_asset::none;
        auto alternate=[&](const char* key,unsigned base){
            if(!values.count(key))return svg_asset::none;
            const unsigned variant=color(attr(values,key));
            if(base==svg_asset::none || variant==svg_asset::none)xml.fail("alternate paint needs two colors");
            return variant;
        };
        layer.alternateFill=alternate("data-catswok-alt-fill",layer.fill);
        layer.alternateStroke=alternate("data-catswok-alt-stroke",layer.stroke);
        layer.fillOpacity=scalar(values,"fill-opacity",1);
        layer.strokeOpacity=scalar(values,"stroke-opacity",1);
        if(layer.fillOpacity<0 || layer.strokeOpacity<0 || layer.fillOpacity>1 || layer.strokeOpacity>1)
            xml.fail("opacity outside [0,1]");
        if(values.count("data-catswok-alpha")){
            if(attr(values,"data-catswok-alpha")!="fixed")xml.fail("unknown data-catswok-alpha");
            layer.fixedAlpha=true;
        }
        if(ellipse){
            if(layer.stroke!=svg_asset::none || layer.fill==svg_asset::none)xml.fail("only fill-only ellipses are supported");
            layer.ellipse={scalar(values,"cx",0),scalar(values,"cy",0),scalar(values,"rx",0),scalar(values,"ry",0)};
            if(layer.ellipse[2]<=0 || layer.ellipse[3]<=0)xml.fail("ellipse radii must be positive");
            noOtherAttributes(values);
            image.layers.push_back(layer);
            continue;
        }
        if(layer.stroke!=svg_asset::none){
            const auto raw=attr(values,"stroke-width");
            Cursor width{raw};
            layer.width=width.number();width.ws();
            if(!width.end() || layer.width<=0)width.fail("invalid stroke width");
            if(attr(values,"stroke-linecap")!="round")xml.fail("expected a round stroke cap");
            const auto join=attr(values,"stroke-linejoin");
            if(join!="round" && join!="miter")xml.fail("expected a round or miter stroke join");
            layer.miterJoin=join=="miter";
        }
        if(layer.fill==svg_asset::none && layer.stroke==svg_asset::none)xml.fail("path has no paint");
        const auto data=attr(values,"d");
        noOtherAttributes(values);
        Cursor path{data};
        bool closed=false;
        path.ws();
        while(!path.end()){
            if(closed)path.fail("unexpected command after close");
            const auto c=path.peek();++path.at;
            if((c=='M')!=layer.commands.empty())path.fail("each path must contain one initial M");
            Command command{};
            int count=0;
            switch(c){
            case 'M':command.op=Op::move;count=2;break;
            case 'L':command.op=Op::line;count=2;break;
            case 'C':command.op=Op::cubic;count=6;break;
            case 'Z':command.op=Op::close;closed=true;break;
            default:path.fail("supported SVG commands are explicit absolute M, L, C, Z");
            }
            for(int i=0;i<count;++i){
                if(i){path.ws();path.take(",");}
                command.p[i]=path.number();
            }
            layer.commands.push_back(command);
            path.ws();
        }
        if(layer.commands.size()<2 || (closed && layer.commands.size()<3) ||
           (layer.fill!=svg_asset::none && !closed))path.fail("expected segments and a closed fill");
        image.layers.push_back(std::move(layer));
    }
    xml.ws();
    if(!xml.end() || image.layers.empty())xml.fail("expected painted paths and end of SVG");
    return image;
}
inline void emit(std::ostream& out,const std::map<std::string,Image>& images){
    out.imbue(std::locale::classic());
    out<<"#pragma once\nnamespace svg_asset::compiled {\n"<<std::setprecision(9)<<std::showpoint;
    std::size_t ordinal=0;
    for(const auto& entry:images){
        out<<"namespace image"<<ordinal++<<" {\n";
        const auto& layers=entry.second.layers;
        for(std::size_t i=0;i<layers.size();++i){
            if(layers[i].commands.empty())continue;
            out<<"inline constexpr Command path"<<i<<"[]={\n";
            for(const auto& c:layers[i].commands){
                constexpr const char* ops[]={"move","line","cubic","close"};
                out<<"    {Op::"<<ops[static_cast<int>(c.op)]<<",{";
                for(auto n:c.p)out<<n<<"f,";
                out<<"}},\n";
            }
            out<<"};\n";
        }
        out<<"inline constexpr Layer layers[]={\n";
        for(std::size_t i=0;i<layers.size();++i){
            const auto& l=layers[i];
            out<<"    {";
            if(l.commands.empty())out<<"nullptr";
            else out<<"path"<<i;
            out<<","<<l.commands.size()<<","<<l.fill<<","<<l.stroke<<","<<l.width<<"f,"
               <<l.fillOpacity<<"f,"<<l.strokeOpacity<<"f,"<<(l.fixedAlpha?"true":"false")<<",{";
            for(auto n:l.ellipse)out<<n<<"f,";
            out<<"},"<<l.alternateFill<<","<<l.alternateStroke<<","<<(l.miterJoin?"true":"false")<<"},\n";
        }
        out<<"};\n}\n";
    }
    out<<"inline constexpr Asset assets[]={\n";ordinal=0;
    for(const auto& [name,image]:images)
        out<<"    {\""<<name<<"\",image"<<ordinal++<<"::layers,"<<image.layers.size()<<"},\n";
    out<<"};\nconstexpr const Asset* find(std::string_view name){\n"
       <<"    for(const auto& asset:assets)if(asset.name==name)return &asset;\n    return nullptr;\n}\n}\n";
}
}
