#pragma once
#include "character_source.h"

namespace character_source {
// Preserve the master and its editor metadata byte for byte between the root tag and the
// generated top-level guide. The runtime never inspects the guide subtree.
inline std::string withGuides(const std::string& source){
    auto root=document(source);auto m=parse(root,"authoring");
    auto box=m.window;const auto delta=m.registration;
    auto local=[&](Point p){return Point{p.x-delta.x,p.y-delta.y};};
    const float width=box.right-box.left,height=box.bottom-box.top;
    std::ostringstream view;view.imbue(std::locale::classic());
    view<<box.left-delta.x-10<<" "<<box.top-delta.y-10<<" "<<width+20<<" "<<height+20;
    root.attrs["viewBox"]=view.str();root.attrs["width"]=std::to_string(int(width+20)*2);
    root.attrs["height"]=std::to_string(int(height+20)*2);
    std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(8)<<source.substr(0,root.begin)<<"<svg";
    for(const auto& kv:root.attrs){
        const char q=kv.second.find('"')==kv.second.npos?'"':'\'';
        o<<" "<<kv.first<<"="<<q<<kv.second<<q;
    }
    o<<">";auto pos=root.openingEnd;std::string contents;
    for(const auto& child:root.children)if(get(child.attrs,"id")=="reference-controls"){
        contents+=source.substr(pos,child.begin-pos);pos=child.end;
    }
    auto close=source.rfind("</",root.end-1);contents+=source.substr(pos,close-pos);
    contents.erase(contents.find_last_not_of(" \t\r\n")+1);o<<contents;
    o<<"\n  <g id=\"reference-controls\" xmlns:inkscape=\"http://www.inkscape.org/namespaces/inkscape\" "
        "inkscape:groupmode=\"layer\" inkscape:label=\"控制参考 · 可隐藏\" fill=\"none\" stroke-linecap=\"round\" stroke-linejoin=\"round\">\n";
    auto rect=[&](const char* id,character::Bounds b,const char* paint){
        o<<"    <rect id=\""<<id<<"\" x=\""<<b.left-delta.x<<"\" y=\""<<b.top-delta.y<<"\" width=\""<<b.right-b.left
         <<"\" height=\""<<b.bottom-b.top<<"\" "<<paint<<"/>\n";
    };
    rect("ref-window",box,"stroke=\"#B46532\" stroke-width=\"1.3\"");
    rect("ref-base-window",{},"stroke=\"#547C86\" stroke-width=\"1\" stroke-dasharray=\"4 3\"");
    o<<"    <g stroke=\"#FF00FF\" stroke-width=\"0.85\">\n";
    auto cross=[&](std::string_view key,Point p){p=local(p);o<<"      <path id=\"ref-"<<key<<"\" d=\"M "<<p.x-3<<" "<<p.y
        <<" h 6 M "<<p.x<<" "<<p.y-3<<" v 6\"/>\n";};
    for(int i=0;i<character::anchorCount;++i)cross(character::anchors[i].substr(5),m.points[i]);
    for(std::size_t side=0;side<m.highlights.size();++side){
        const auto& h=m.highlights[side];if(!h.present)continue;
        const auto name=std::string(character::highlightMarkers[side].substr(5));
        const auto& positions=h.positions;
        cross(name,positions.rest);
        if(distance(positions.rest,positions.turned)>.001f){
            auto a=local(positions.rest),b=local(positions.turned);cross(name+"-turned",positions.turned);
            o<<"      <path stroke-dasharray=\"2 1.5\" d=\"M "<<a.x<<" "<<a.y<<" L "<<b.x<<" "<<b.y<<"\"/>\n";
        }
    }
    cross("tail-root",m.spine.front());cross("tail-tip",m.spine.back());
    // A parked wok and spatula provide the reference for the moving grip endpoints.
    for(auto side:{character::shoulderL,character::shoulderR}){
        const bool left=side==character::shoulderL;
        const Point grip=left?Point{92.8314f,208.8209f}:Point{241.6f,206.88f};
        cross(left?"grip-left":"grip-right",grip);
        auto a=local(m.points[side]),b=local(grip);
        o<<"      <path stroke-dasharray=\"2 2\" d=\"M "<<a.x<<" "<<a.y<<" L "<<b.x<<" "<<b.y<<"\"/>\n";
    }
    const auto center=local(m.points[character::face]);
    o<<"      <ellipse cx=\""<<center.x<<"\" cy=\""<<center.y<<"\" rx=\""<<m.radius.x<<"\" ry=\""<<m.radius.y<<"\" stroke-dasharray=\"2 2\"/>\n";
    o<<"      <path id=\"ref-tail-axis\" stroke-dasharray=\"2 1.5\" d=\"M";
    for(auto pt:m.spine){auto p=local(pt);o<<" "<<p.x<<" "<<p.y;}o<<"\"/>\n";
    o<<"      <path id=\"ref-tail-zone\" stroke-dasharray=\"3 2\" fill=\"#FF00FF\" fill-opacity=\".045\" d=\"M";
    for(auto pt:m.zone){auto p=local(pt);o<<" "<<p.x<<" "<<p.y;}o<<" Z\"/>\n";
    for(auto sides:{std::make_pair(character::earBaseL,character::earTipL),std::make_pair(character::earBaseR,character::earTipR)}){
        auto a=local(m.points[sides.first]),b=local(m.points[sides.second]);
        o<<"      <path stroke-dasharray=\"2 1.5\" d=\"M "<<a.x<<" "<<a.y<<" L "<<b.x<<" "<<b.y<<"\"/>\n";
    }
    o<<"    </g>\n  </g>\n</svg>"<<source.substr(root.end);return o.str();
}
}
