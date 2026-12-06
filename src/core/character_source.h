#pragma once
#include "character.h"
#include "svg_source.h"
#include <cstdlib>

namespace character_source {
using Point=character::Point;
using Attrs=svg_source::Cursor::Attrs;
struct Node {std::string tag;Attrs attrs;std::vector<Node> children;std::size_t begin=0,openingEnd=0,end=0;};
inline std::string get(const Attrs& a,const std::string& k,const std::string& fallback={}){
    auto i=a.find(k);return i==a.end()?fallback:i->second;
}
struct Xml : svg_source::Cursor {
    explicit Xml(std::string_view s):Cursor{s}{}
    std::string token(){
        const auto start=at;
        while(letter(peek())||digit(peek())||peek()=='-'||peek()==':'||peek()=='_'||peek()=='.')++at;
        if(start==at)fail("expected XML name");
        return std::string(text.substr(start,at-start));
    }
    void through(std::string_view endTag){
        auto pos=text.find(endTag,at);if(pos==text.npos)fail("unterminated XML markup");at=pos+endTag.size();
    }
    void trivia(){for(;;){ws();if(take("<!--"))through("-->");else if(take("<?"))through("?>");else return;}}
    Node node(unsigned depth=0){
        if(depth>64)fail("character SVG groups too deep");
        const auto begin=at;require("<");Node n{token(),{},{},begin};
        for(;;){
            ws();if(take("/>")){n.openingEnd=n.end=at;return n;}if(take(">")){n.openingEnd=at;break;}
            auto k=token();ws();require("=");ws();char q=peek();
            if(q!='\'' && q!='"')fail("expected quoted attribute");
            auto start=++at;while(!end() && peek()!=q)++at;if(end())fail("unterminated attribute");
            if(!n.attrs.emplace(k,text.substr(start,at-start)).second)fail("duplicate XML attribute");
            ++at;
        }
        for(;;){
            trivia();
            if(take("</")){if(token()!=n.tag)fail("mismatched closing tag");ws();require(">");n.end=at;return n;}
            if(end())fail("unterminated group");
            if(peek()=='<')n.children.push_back(node(depth+1));
            else while(!end() && peek()!='<')++at;
        }
    }
};
struct Matrix {double a=1,b=0,c=0,d=1,x=0,y=0;
    Point map(float px,float py)const{return {float(a*px+c*py+x),float(b*px+d*py+y)};}
};
inline Matrix join(Matrix l,Matrix r){return {l.a*r.a+l.c*r.b,l.b*r.a+l.d*r.b,l.a*r.c+l.c*r.d,
    l.b*r.c+l.d*r.d,l.a*r.x+l.c*r.y+l.x,l.b*r.x+l.d*r.y+l.y};}
inline Matrix transform(const std::string& text){
    svg_source::Cursor c{text};Matrix result;c.ws();
    while(!c.end()){
        auto start=c.at;while(c.letter(c.peek()))++c.at;
        const auto op=c.text.substr(start,c.at-start);c.ws();c.require("(");std::vector<float> v;
        for(;;){c.ws();if(c.take(")"))break;v.push_back(c.number());c.ws();c.take(",");}
        Matrix m;
        if(op=="matrix" && v.size()==6)m={v[0],v[1],v[2],v[3],v[4],v[5]};
        else if(op=="translate" && (v.size()==1||v.size()==2)){m.x=v[0];m.y=v.size()==2?v[1]:0;}
        else if(op=="scale" && (v.size()==1||v.size()==2)){m.a=v[0];m.d=v.back();}
        else if(op=="rotate" && (v.size()==1||v.size()==3)){
            double t=v[0]*.017453292519943295;m.a=m.d=std::cos(t);m.b=std::sin(t);m.c=-m.b;
            if(v.size()==3){m.x=v[1]-m.a*v[1]-m.c*v[2];m.y=v[2]-m.b*v[1]-m.d*v[2];}
        }else c.fail("unsupported character transform");
        result=join(result,m);c.ws();c.take(",");c.ws();
    }
    return result;
}
inline float scalar(const Attrs& a,const char* key,float fallback=0){
    auto i=a.find(key);if(i==a.end())return fallback;
    svg_source::Cursor c{i->second};auto v=c.number();c.ws();if(!c.end())c.fail(key);return v;
}
using Cmd=svg_asset::Command;using Op=svg_asset::Op;
inline Point lerp(Point a,Point b,float t){return {a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t};}
inline float distance(Point a,Point b){return std::hypot(a.x-b.x,a.y-b.y);}
inline Point at(const Cmd& c,int v){return {c.p[2*v],c.p[2*v+1]};}
inline Point end(const Cmd& c){return at(c,c.op==Op::cubic?2:0);}
inline Cmd cubic(Point a,Point b,Point c){return {Op::cubic,{a.x,a.y,b.x,b.y,c.x,c.y}};}
// Undo exact de Casteljau splits before nonlinear projection. This preserves animated geometry
// when an editor adds a node without altering its curve.
inline bool weld(Point start,Cmd& left,const Cmd& right){
    if(left.op!=Op::cubic||right.op!=Op::cubic)return false;
    auto mid=end(left),last=end(right);float a=distance(at(left,1),mid),b=distance(mid,at(right,0));
    if(a<.001f||b<.001f)return false;
    float t=a/(a+b);auto p=lerp(start,at(left,0),1/t),q=lerp(last,at(right,1),1/(1-t));
    auto h=lerp(p,q,t),u=lerp(at(left,0),h,t),v=lerp(h,at(right,1),t);
    if(distance(u,at(left,1))>.001f||distance(v,at(right,0))>.001f||distance(lerp(u,v,t),mid)>.001f)return false;
    left=cubic(p,q,last);return true;
}
inline std::vector<Cmd> path(const std::string& d,Matrix m){
    svg_source::Cursor c{d};std::vector<Cmd> out;Point p{},start{},handle{};char op=0,prev=0;
    auto number=[&](){c.ws();c.take(",");return c.number();};
    auto mapped=[&](Point v){return m.map(v.x,v.y);};
    while(true){
        c.ws();if(c.end())break;
        if(c.letter(c.peek()))op=c.text[c.at++];else if(!op)c.fail("expected character path command");
        bool rel=op>='a' && op<='z';char k=rel?char(op-'a'+'A'):op;
        auto point=[&](){float x=number(),y=number();return Point{x+(rel?p.x:0),y+(rel?p.y:0)};};
        if(out.empty()&&k!='M')c.fail("character path requires an initial move");
        if(prev=='Z'&&k!='M'&&k!='Z'){
            auto origin=mapped(start);out.push_back({Op::move,{origin.x,origin.y}});
        }
        Cmd next{};Point dest=p;
        if(k=='Z'){next.op=Op::close;dest=start;op=0;}
        else if(k=='M'||k=='L'||k=='H'||k=='V'){
            if(k=='H'){float x=number();dest.x=x+(rel?p.x:0);}
            else if(k=='V'){float y=number();dest.y=y+(rel?p.y:0);}else dest=point();
            auto a=mapped(dest);next={k=='M'?Op::move:Op::line,{a.x,a.y}};
            if(k=='M'){start=dest;op=rel?'l':'L';}
        }else if(k=='C'||k=='S'||k=='Q'||k=='T'){
            Point a,b;
            if(k=='C'){a=point();b=point();dest=point();handle=b;}
            else if(k=='S'){a=(prev=='C'||prev=='S')?lerp(handle,p,2):p;b=point();dest=point();handle=b;}
            else{auto q=k=='Q'?point():((prev=='Q'||prev=='T')?lerp(handle,p,2):p);dest=point();a=lerp(p,q,2.f/3);b=lerp(dest,q,2.f/3);handle=q;}
            next=cubic(mapped(a),mapped(b),mapped(dest));
        }else c.fail("unsupported character path command");
        while(next.op==Op::cubic && out.size()>=2 && out.back().op==Op::cubic){
            Cmd merged=out.back();if(!weld(end(out[out.size()-2]),merged,next))break;
            out.pop_back();next=merged;
        }
        out.push_back(next);p=dest;prev=k;
    }
    if(out.size()<2)throw std::runtime_error("empty character path");
    return out;
}
// The arm bends along its x axis. Sample curves through the bending region at
// load time so the SVG can keep smooth curves with a few editable nodes.
// A cap beyond either end follows the joint's tangent as a single Bézier.
inline std::vector<Cmd> sampleArm(const std::vector<Cmd>& path) {
    constexpr float step = 3.f;
    std::vector<Cmd> sampled;
    sampled.reserve(path.size());
    Point from{};
    for (const auto& command : path) {
        if (command.op == Op::cubic) {
            const auto a = at(command, 0), b = at(command, 1), to = end(command);
            const auto [left, right] = std::minmax({from.x, a.x, b.x, to.x});
            const float width = std::min(right - left, character::armSpan);
            if (left < character::armSpan && right > 0 && width > step) {
                const int segments = int(std::ceil(width / step));
                if (sampled.size() + segments > 8192)
                    throw std::runtime_error("arm path exceeds the SVG command limit");
                for (int i = 1; i < segments; ++i) {
                    const double t = double(i) / segments, u = 1 - t;
                    auto coordinate = [&](float start, float control1, float control2, float finish) {
                        return float(u*u*u*start + 3*u*u*t*control1 + 3*u*t*t*control2 + t*t*t*finish);
                    };
                    sampled.push_back({Op::line, {coordinate(from.x, a.x, b.x, to.x),
                                                 coordinate(from.y, a.y, b.y, to.y)}});
                }
                sampled.push_back({Op::line, {to.x, to.y}});
                from = to;
                continue;
            }
        }
        sampled.push_back(command);
        if (command.op != Op::close)
            from = end(command);
    }
    return sampled;
}
inline std::vector<Point> polyline(const std::vector<Cmd>& path){
    std::vector<Point> out;
    for(const auto& c:path){
        if(c.op==Op::close)continue;
        if(c.op!=Op::cubic){out.push_back(end(c));continue;}
        Point from=out.back();
        for(int i=1;i<=24;++i){float t=i/24.f;auto a=lerp(from,at(c,0),t),b=lerp(at(c,0),at(c,1),t),d=lerp(at(c,1),end(c),t);
            out.push_back(lerp(lerp(a,b,t),lerp(b,d,t),t));}
    }
    return out;
}
struct HighlightBinding{
    Point origin{};
    character::EarHighlight positions{};
    bool present=false;
};
struct Model{
    std::string name;
    std::array<svg_source::Image,character::partCount> paint;
    std::array<bool,character::partCount> namedPaint{};
    std::array<Point,character::anchorCount> points{};
    std::array<bool,character::anchorCount> present{};
    Point radius{},registration{};character::Bounds window{};
    std::array<HighlightBinding,2> highlights{};
    std::vector<Point> spine,zone;std::vector<character::Pin> pins;
};
inline std::string trim(std::string text){
    const auto first=text.find_first_not_of(" \t\r\n");
    if(first==text.npos)return {};
    return text.substr(first,text.find_last_not_of(" \t\r\n")-first+1);
}
inline Attrs presentation(const Node& n,Attrs inherited){
    for(auto key:{"fill","stroke","fill-opacity","stroke-opacity","stroke-width","stroke-linejoin",
                  "data-catswok-alt-fill","data-catswok-alt-stroke","data-rig-sample-curves"})
        if(n.attrs.count(key))inherited[key]=n.attrs.at(key);
    std::istringstream declarations(get(n.attrs,"style"));std::string declaration;
    while(std::getline(declarations,declaration,';')){
        auto split=declaration.find(':');if(split==declaration.npos)continue;
        auto key=trim(declaration.substr(0,split)),value=trim(declaration.substr(split+1));
        if(key=="fill"||key=="stroke"||key=="fill-opacity"||key=="stroke-opacity"||key=="stroke-width"||key=="stroke-linejoin")
            inherited[key]=value;
    }
    return inherited;
}
inline unsigned paintColor(std::string value){
    if(value.compare(0,5,"url(#")==0){
        auto end=value.find(')');
        if(end==value.npos)throw std::runtime_error("invalid SVG paint server");
        value=trim(value.substr(end+1));
        if(value.empty())throw std::runtime_error("editor paint server needs an explicit solid fallback");
    }
    return svg_source::color(value);
}
inline void walk(const Node& n,Model& model,Matrix m,Attrs style,int part,bool binding=false){
    const auto id=get(n.attrs,"id");
    if(id=="reference-controls" || n.tag=="title"||n.tag=="desc"||n.tag=="metadata"||n.tag=="defs"||n.tag=="sodipodi:namedview")return;
    m=join(m,transform(get(n.attrs,"transform")));
    if(get(n.attrs,"data-rig-space")=="arm")m={}; // local shoulder-to-grip artwork; the host supplies its moving endpoints.
    if(id=="bindings" || id.compare(0,9,"bindings-")==0)binding=true;
    for(std::size_t side=0;side<character::highlightMarkers.size();++side)if(id==character::highlightMarkers[side]){
        auto& light=model.highlights[side];
        if(!binding)throw std::runtime_error(id+" must be in a bindings layer");
        if(light.present)throw std::runtime_error("duplicate "+id);
        if(n.tag=="circle"){
            light.positions.rest=light.positions.turned=m.map(scalar(n.attrs,"cx"),scalar(n.attrs,"cy"));
        }else if(n.tag=="line"){
            light.positions.rest=m.map(scalar(n.attrs,"x1"),scalar(n.attrs,"y1"));
            light.positions.turned=m.map(scalar(n.attrs,"x2"),scalar(n.attrs,"y2"));
        }else throw std::runtime_error(id+" needs a circle or a line");
        light.present=true;
    }
    if(binding){
        auto p=m.map(scalar(n.attrs,"cx"),scalar(n.attrs,"cy"));
        for(int i=0;i<character::anchorCount;++i)if(id==character::anchors[i]){
            if(model.present[i])throw std::runtime_error("duplicate "+id);
            if(n.tag!=(i==character::face?"ellipse":"circle"))throw std::runtime_error("wrong marker for "+id);
            model.points[i]=p;model.present[i]=true;
            if(i==character::face){
                if(std::abs(m.b)+std::abs(m.c)>.0001)throw std::runtime_error("rest face axes must be horizontal and vertical");
                model.radius={float(std::abs(m.a)*scalar(n.attrs,"rx")),float(std::abs(m.d)*scalar(n.attrs,"ry"))};
            }
        }
        if(id=="bind-tail-spine"||id=="bind-tail-zone"){
            auto& dest=id=="bind-tail-spine"?model.spine:model.zone;
            if(!dest.empty())throw std::runtime_error("duplicate "+id);
            auto cs=path(get(n.attrs,"d"),m);if(id=="bind-tail-zone" && cs.back().op!=Op::close)throw std::runtime_error("open "+id);
            dest=polyline(cs);
        }
        if(n.attrs.count("data-wag")){
            auto x=scalar(n.attrs,"data-wag"),y=scalar(n.attrs,"data-lift");
            if(x<0||x>1||y<0||y>1)throw std::runtime_error("tail weight outside [0,1]");
            model.pins.push_back({p,{x,y}});
        }
    }else{
        for(int i=0;i<character::partCount;++i)if(id==character::parts[i]){
            if(model.namedPaint[i])throw std::runtime_error("duplicate paint group "+id);
            model.namedPaint[i]=true;part=i;
            if(i==character::foldL||i==character::foldR)model.highlights[i==character::foldL?0:1].origin=m.map(0,0);
        }
        style=presentation(n,std::move(style));
        if(n.tag=="path"||n.tag=="ellipse"||n.tag=="circle"){
            if(part<0)throw std::runtime_error("geometry outside a character paint group: "+id);
            svg_source::Layer l;l.fill=paintColor(get(style,"fill","#000000"));l.stroke=paintColor(get(style,"stroke","none"));
            l.alternateFill=svg_source::color(get(style,"data-catswok-alt-fill","none"));l.alternateStroke=svg_source::color(get(style,"data-catswok-alt-stroke","none"));
            l.fillOpacity=scalar(style,"fill-opacity",1);l.strokeOpacity=scalar(style,"stroke-opacity",1);
            l.width=scalar(style,"stroke-width",1)*float(std::sqrt(std::abs(m.a*m.d-m.b*m.c)));
            l.miterJoin=get(style,"stroke-linejoin")=="miter";
            if(l.fillOpacity<0||l.fillOpacity>1||l.strokeOpacity<0||l.strokeOpacity>1||l.width<0)
                throw std::runtime_error("invalid paint opacity or width in "+id);
            if(n.tag=="path"){
                l.commands=path(get(n.attrs,"d"),m);
                if(part>=character::armFillL && get(style,"data-rig-sample-curves")=="1")
                    l.commands=sampleArm(l.commands);
            }else{
                if(std::abs(m.b)+std::abs(m.c)>.0001)throw std::runtime_error("rotated ellipse: convert to path in "+id);
                auto pos=m.map(scalar(n.attrs,"cx"),scalar(n.attrs,"cy"));float r=scalar(n.attrs,"r");
                l.ellipse={pos.x,pos.y,float(std::abs(m.a)*scalar(n.attrs,"rx",r)),float(std::abs(m.d)*scalar(n.attrs,"ry",r))};
                if(l.ellipse[2]<=0||l.ellipse[3]<=0)throw std::runtime_error("invalid ellipse in "+id);
            }
            model.paint[part].layers.push_back(std::move(l));
        }else if(n.tag!="g"&&n.tag!="svg")throw std::runtime_error("unsupported character element "+n.tag+" in "+id);
    }
    for(const auto& child:n.children)walk(child,model,m,style,part,binding);
}
inline void stripSvgPrefix(Node& n,const std::string& prefix){
    if(n.tag.compare(0,prefix.size(),prefix)==0)n.tag.erase(0,prefix.size());
    for(auto& child:n.children)stripSvgPrefix(child,prefix);
}
inline Node document(const std::string& text){
    Xml xml(text);xml.trivia();auto root=xml.node();xml.trivia();
    for(const auto& attr:root.attrs){
        if(attr.first.rfind("xmlns:",0)!=0||attr.second!="http://www.w3.org/2000/svg")continue;
        const std::string prefix=attr.first.substr(6)+":";
        if(root.tag==prefix+"svg")root.attrs["xmlns"]=attr.second;
        stripSvgPrefix(root,prefix);
    }
    if(!xml.end()||root.tag!="svg"||get(root.attrs,"xmlns")!="http://www.w3.org/2000/svg")throw std::runtime_error("expected an SVG document");
    return root;
}
inline Model parse(const Node& root,const std::string& name){
    if(get(root.attrs,"data-catswok-rig")!="1")throw std::runtime_error("expected CatsWok character rig version 1");
    Model m;m.name=name;walk(root,m,{},{},-1);
    for(int i=0;i<character::anchorCount;++i)if(!m.present[i])throw std::runtime_error("missing "+std::string(character::anchors[i]));
    if(m.radius.x<=0||m.radius.y<=0||m.spine.size()<2||distance(m.spine.front(),m.spine.back())<.01f||m.zone.size()<3)throw std::runtime_error("invalid face surface, bind-tail-spine or bind-tail-zone");
    for(int i=0;i<character::partCount;++i){
        using namespace character;
        if(i==tailDetail||i==bodyDetail||i==headDetail||i==bib)continue;
        if(m.paint[i].layers.empty())throw std::runtime_error("missing paint group "+std::string(parts[i]));
    }
    for(auto i:{character::eyeL,character::eyeR}){
        const float x=(m.points[i].x-m.points[character::face].x)/m.radius.x;
        const float y=(m.points[i].y-m.points[character::face].y)/m.radius.y;
        if(x*x+y*y>1)throw std::runtime_error(std::string(character::anchors[i])+" lies outside bind-face");
    }
    for(auto pair:{std::make_pair(character::earBaseL,character::earTipL),std::make_pair(character::earBaseR,character::earTipR)})
        if(distance(m.points[pair.first],m.points[pair.second])<.01f)throw std::runtime_error(std::string(character::anchors[pair.second])+" coincides with its ear base");
    for(auto i:{character::armFillL,character::armFillR,character::body,character::head}){
        const auto& s=m.paint[i].layers;
        if(s.size()!=1||s[0].commands.empty()||s[0].commands.back().op!=Op::close)throw std::runtime_error(std::string(character::parts[i])+" needs a single closed silhouette");
    }
    for(auto i:{character::rimL,character::irisL,character::pupilL,character::rimR,character::irisR,character::pupilR})
        if(m.paint[i].layers.size()!=1||m.paint[i].layers[0].ellipse[2]<=0)throw std::runtime_error(std::string(character::parts[i])+" needs an ellipse");
    // Register the authored seated pivot to the shared kitchen. Foreleg material uses its own local axis.
    const float dx=191.f-m.points[character::seat].x,dy=282.f-m.points[character::seat].y;
    m.registration={dx,dy};
    auto align=[&](Point& p){p.x+=dx;p.y+=dy;};
    for(auto& p:m.points)align(p);
    for(auto& h:m.highlights){
        if(!h.present)h.positions={h.origin,h.origin};
        align(h.positions.rest);align(h.positions.turned);
    }
    for(auto& p:m.spine)align(p);for(auto& p:m.zone)align(p);for(auto& p:m.pins)align(p.at);
    character::Bounds window;
    const float extraX=std::max(0.f,m.radius.x-82.f),extraY=std::max(0.f,m.radius.y-62.f);
    for(int i=0;i<character::armFillL;++i)for(auto& l:m.paint[i].layers){
        Point shift{dx,dy};
        if(i==character::foldL||i==character::foldR){
            const auto origin=m.highlights[i==character::foldL?0:1].origin;
            shift={-origin.x,-origin.y}; // The renderer places this local motif at its animated attachment.
        }
        if(l.ellipse[2]>0){l.ellipse[0]+=shift.x;l.ellipse[1]+=shift.y;}
        for(auto& cmd:l.commands){
            int n=cmd.op==Op::cubic?3:(cmd.op==Op::close?0:1);
            for(int j=0;j<n;++j){cmd.p[2*j]+=shift.x;cmd.p[2*j+1]+=shift.y;}
        }
        // Start with the original calibrated head/torso envelope. Reserve the growth of new art
        // plus its pose excursion on the affected side. Window registration remains fixed during play.
        // All facial details are clipped to the head. Include the complete head coat and the visible body.
        if(i>character::head)continue;
        auto grow=[&](Point p){
            const float edge=l.stroke==svg_asset::none?0.f:l.width*.5f;
            const float bend=std::abs(p.x-191.f)*.022f;
            window.left=std::min(window.left,p.x-edge-20-extraX*.35f-bend);
            window.right=std::max(window.right,p.x+edge+20+extraX*.35f+bend);
            const float top=p.y-edge;
            if(top<13.f)window.top=std::min(window.top,top-22.f-(13.f-top)*.45f-extraY*.3f);
            window.bottom=std::max(window.bottom,p.y+edge+22.f+extraY*.3f);
        };
        if(l.ellipse[2]>0){
            grow({l.ellipse[0]-l.ellipse[2],l.ellipse[1]-l.ellipse[3]});
            grow({l.ellipse[0]+l.ellipse[2],l.ellipse[1]+l.ellipse[3]});
        }else for(auto p:polyline(l.commands))grow(p);
    }
    // In arm space the strip runs from x=0 at the shoulder to x=60 at the grip.
    // An overhanging cuff can point in any direction as the kitchen moves.
    for(int i=character::armFillL;i<character::partCount;++i){
        float reach=0;
        for(const auto& layer:m.paint[i].layers){
            const auto radius=[&](Point p){
                return std::hypot(p.x-std::clamp(p.x,0.f,character::armSpan),p.y)
                    +(layer.stroke==svg_asset::none?0.f:layer.width*.5f);
            };
            if(layer.ellipse[2]>0){
                const auto& e=layer.ellipse;
                reach=std::max(reach,radius({e[0],e[1]})+std::max(e[2],e[3]));
            }else for(auto p:polyline(layer.commands))reach=std::max(reach,radius(p));
        }
        const bool left=i<character::armFillR;
        character::include(window,m.points[left?character::shoulderL:character::shoulderR],reach+27);
        character::include(window,{left?92.f:242.f,207.f},reach+36);
    }
    m.window={std::floor(window.left),std::floor(window.top),std::ceil(window.right),std::ceil(window.bottom)};
    return m;
}
inline Model parse(const std::string& text,const std::string& name){return parse(document(text),name);}
}
