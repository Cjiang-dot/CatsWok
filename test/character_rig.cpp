#include "core/character_guides.h"
#include "core/content_registry.h"
#include <cmath>
#include <cstdio>

namespace {
using namespace character;
bool near(float a,float b){return std::abs(a-b)<.0001f;}

std::string master(){
    std::string xml="<svg xmlns='http://www.w3.org/2000/svg' data-catswok-rig='1'><g transform='translate(8 7)'>";
    for(int i=0;i<partCount;++i){
        if(i==tailDetail||i==bodyDetail||i==headDetail||i==bib)continue;
        xml+="<g id='"+std::string(parts[i])+"'>";
        if(i==rimL||i==irisL||i==pupilL||i==rimR||i==irisR||i==pupilR)
            xml+="<ellipse cx='165' cy='120' rx='8' ry='7'/>";
        else xml+="<path d='M125 130 c0 -16 18 -16 18 0 l0 6 z'/>";
        xml+="</g>";
    }
    xml+="<g id='bindings'>";
    std::array<Point,anchorCount> positions={{{191,282},{191,121},{155,121},{227,121},{145,75},{237,75},
        {132,19},{250,19},{155,175},{227,175}}};
    for(int i=0;i<anchorCount;++i){
        xml+=(i==face?"<ellipse rx='82' ry='62'":"<circle r='1'");
        xml+=" id='"+std::string(anchors[i])+"' cx='"+std::to_string(positions[i].x)+"' cy='"+std::to_string(positions[i].y)+"'/>";
    }
    return xml+"<path id='bind-tail-spine' d='M 20 20 l 30 0'/><path id='bind-tail-zone' d='M 16 15 h 40 v 10 h -40 Z'/></g></g></svg>";
}
void replace(std::string& text,const std::string& from,const std::string& to){
    text.replace(text.find(from),from.size(),to);
}
bool rejects(std::string text,const std::string& from,const std::string& to,const std::string& expected){
    replace(text,from,to);
    try{character_source::parse(text,"test");}
    catch(const std::exception& e){return std::string(e.what()).find(expected)!=std::string::npos;}
    return false;
}
bool earHighlightBindings(const std::string& source){
    auto marked=source;
    const std::string line="<line id='bind-ear-highlight-left' x1='2' y1='1' x2='10' y2='6'/>";
    replace(marked,"<g id='fold-left'>","<g id='fold-left' transform='translate(133 52) scale(-1 1)'>"
        "<g id='bindings-highlight-left'>"+line+"</g>");
    replace(marked,"<g id='fold-right'>","<g id='fold-right' transform='translate(249 52)'>"
        "<g id='bindings-highlight-right'><circle id='bind-ear-highlight-right' cx='3' cy='-2' r='1'/></g>");
    auto model=character_source::parse(marked,"lights");
    const auto& left=model.highlights[0].positions;
    const auto& right=model.highlights[1].positions;
    const auto mid=left.position(-.5f);
    const auto& first=model.paint[foldL].layers[0].commands.front();
    if(left.rest.x!=131||left.rest.y!=53||mid.x!=127||mid.y!=55.5f||left.position(2).x!=123||
       left.turned.y!=58||right.rest.x!=252||right.position(1).y!=50||first.p[0]!=-125||first.p[1]!=130)return false;
    auto guides=character_source::withGuides(marked);
    return guides.find("ref-ear-highlight-left-turned")!=guides.npos &&
        guides.find("ref-ear-highlight-right-turned")==guides.npos &&
        rejects(marked,line,line+line,"duplicate bind-ear-highlight-left") &&
        rejects(marked,line,"<path id='bind-ear-highlight-left'/>","needs a circle or a line") &&
        rejects(marked,"id='bindings-highlight-left'","id='unbound-left'","must be in a bindings layer");
}
bool armSampling(){
    using namespace character_source;
    const auto authored=path("M 0 -11.5 Q 30 -8.5 60 -13.5 C 75 -13.5 75 13.5 60 13.5", {});
    auto sampled=sampleArm(authored);
    if(sampled.size()!=22 || sampled.back().op!=Op::cubic || sampled.back().p!=authored.back().p)return false;
    for(int i=1;i<=20;++i){
        auto vertex=end(sampled[i]);
        auto expected=-11.5f+.3f*i-.02f*i*i;
        if(sampled[i].op!=Op::line || !near(vertex.x,3.f*i) || !near(vertex.y,expected))return false;
    }
    return true;
}
}

int main(){
    const auto source=master();
    auto model=character_source::parse(source,"test");
    if(model.registration.x!=-8 || model.registration.y!=-7 || model.points[face].x!=191 ||
       model.paint[body].layers[0].commands[0].p[0]!=125)return 1;
    const auto split=character_source::path("M125 130 c0 -8 4.5 -12 9 -12 s9 4 9 12",{});
    const auto whole=character_source::path("M125 130 c0 -16 18 -16 18 0",{});
    if(split.size()!=whole.size()||split[1].p!=whole[1].p)return 2;
    const auto continued=character_source::path("M2 3 h3 v4 z l1 2",{});
    if(continued.size()!=6 || continued[4].op!=svg_asset::Op::move ||
       continued[4].p[0]!=2 || continued[5].p[1]!=5)return 2;
    const auto guides=character_source::withGuides(source);
    if(character_source::withGuides(guides)!=guides || guides.find("ref-grip-left")==guides.npos)return 3;
    auto prefixed=source;
    replace(prefixed,"<svg xmlns=","<svg:svg xmlns:svg='http://www.w3.org/2000/svg' xmlns=");
    replace(prefixed,"</svg>","</svg:svg>");
    replace(prefixed,"<g id='head-coat'>","<svg:g id='head-coat'>");
    const auto headEnd=prefixed.find("</g>",prefixed.find("id='head-coat'"));
    prefixed.replace(headEnd,4,"</svg:g>");
    if(character_source::parse(character_source::withGuides(prefixed),"test").paint[head].layers.size()!=1)return 3;
    auto changed=guides;replace(changed,"#FF00FF","#66FF33");
    auto guided=character_source::parse(changed,"test");
    for(int i=0;i<partCount;++i){
        if(model.paint[i].layers.size()!=guided.paint[i].layers.size())return 4;
        for(size_t j=0;j<model.paint[i].layers.size();++j){
            auto& a=model.paint[i].layers[j];auto& b=guided.paint[i].layers[j];
            if(a.fill!=b.fill||a.stroke!=b.stroke||a.commands.size()!=b.commands.size())return 4;
            for(size_t k=0;k<a.commands.size();++k)if(a.commands[k].op!=b.commands[k].op||a.commands[k].p!=b.commands[k].p)return 4;
        }
    }
    auto fluffy=source;replace(fluffy,"<g id='bindings'>","<g id='body-detail'><ellipse cx='-16' cy='308' rx='65' ry='12'/></g><g id='bindings'>");
    if(character_source::parse(fluffy,"test").window.left>=-81)return 5;
    if(!rejects(source,"bind-seat","changed-seat","missing bind-seat") ||
       !rejects(source,"id='head-coat'","id='body-coat'","duplicate paint group body-coat") ||
       !rejects(source,"l 30 0","l 0 0","bind-tail-spine") ||
       !rejects(source,"cx='155.000000' cy='121.000000'","cx='38' cy='121'","bind-eye-left"))return 6;
    Skin rig{};rig.spine=model.spine.data();rig.spineSize=model.spine.size();rig.zone=model.zone.data();rig.zoneSize=model.zone.size();
    if(tailWeight(rig,{50,20}).x!=1||tailWeight(rig,{20,20}).x!=0||tailWeight(rig,{45,14}).x!=0)return 7;
    const auto middle=tailWeight(rig,{35,20});if(middle.x<=0||middle.x>=1)return 8;
    const auto* black=plugins::content().baseRig.get();
    if(!black || !black->paints[head] || black->window.left!=0 || black->window.top!=0 ||
       black->window.right!=384 || black->window.bottom!=422)return 9;
    if(!near(tailWeight(*black,{290,249}).x,.30f))return 10;
    if(!earHighlightBindings(source))return 11;
    if(!armSampling())return 12;
    std::puts("Single-file character registration, arm sampling, guides, oversized art, ear highlights and tail weights passed.");
}
