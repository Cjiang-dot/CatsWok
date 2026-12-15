#pragma once
#include "art_primitives.h"
#include "core/catmesh_runtime.h"
#include "svg_asset.h"
#include <climits>
#include <cstring>
#include <functional>
#include <memory>
#include <utility>
#include <vector>
namespace art {
using MeshPaths = std::vector<std::unique_ptr<GraphicsPath>>;
struct RadialGradientBrush {
    PointF from, to;
    float radius = 0;
    std::vector<Color> colors;
    std::vector<float> stops;
};
} // namespace art
#ifdef _WIN32
#include "platform/windows/plugin_graphics.h"
#elif defined(__APPLE__)
#include "platform/macos/plugin_graphics.h"
#else
#include "platform/ubuntu/plugin_graphics.h"
#endif
namespace art {
inline void image(Graphics &g, const plugins::Image &a, BYTE alpha = 255, float pngWidth = 32,
                  float pngHeight = 0) {
    if (a.svg)
        svg_asset::render(g, *a.svg, alpha);
    else if (a.png) {
        if (!pngHeight)
            pngHeight = pngWidth * a.box[3] / a.box[2];
        drawPng(g, a.png, {-pngWidth / 2, -pngHeight / 2, pngWidth, pngHeight}, alpha);
    }
}
inline bool simpleClip(Graphics &g, const catmesh::Model &m, const MeshPaths &paths, int i) {
    if (i < 0)
        return true;
    auto &c = m.clips[i];
    if (c.op == 0)
        return true;
    if (c.op == 1)
        return false;
    if (c.op == 2) {
        g.SetClip(paths[c.mask].get(), CombineModeIntersect);
        return true;
    }
    return simpleClip(g, m, paths, c.left) && simpleClip(g, m, paths, c.right);
}
// Same rules as simpleClip, but folded into a region instead of the graphics clip, so a
// caller can ask where a pass actually paints before anything is drawn.
inline bool clipRegion(Region &r, const catmesh::Model &m, const MeshPaths &paths, int i) {
    if (i < 0)
        return true;
    auto &c = m.clips[i];
    if (c.op == 0)
        return true;
    if (c.op == 1)
        return false;
    if (c.op == 2) {
        if (c.mask < 0 || !paths[c.mask])
            return false;
        Region mask(paths[c.mask].get());
        r.Intersect(&mask);
        return true;
    }
    return clipRegion(r, m, paths, c.left) && clipRegion(r, m, paths, c.right);
}
inline Color tinted(uint32_t source, uint32_t base, uint32_t tint, double alpha) {
    auto channel = [&](int n) {
        return BYTE(std::clamp(int((source >> n) & 255) + int((tint >> n) & 255) - int((base >> n) & 255), 0, 255));
    };
    return Color(BYTE(std::round((source >> 24) * alpha)), channel(16), channel(8), channel(0));
}
inline void paintMesh(Graphics &g, GraphicsPath &path, const catmesh::Part &p, const catmesh::Cell &cell,
                      RectF box,unsigned monochrome=svg_asset::none,bool mirrored=false) {
    auto sample = p.captured ? cell.sample(p.paints, catmesh::blend) : catmesh::Paint{};
    // `box` arrives in drawn space, so a reflected shape only needs the paint inside it turned
    // over: the spot at u of the box is read at 1-u. Without this the shading keeps the side it
    // was traced on, and a right turn draws the siamese ear patch on the ear the left turn
    // drew it on - a colour step at the other ear's root that no outline follows.
    if (mirrored) {
        sample.start.x = 1 - sample.start.x;
        sample.end.x = 1 - sample.end.x;
    }
    auto base = p.captured ? p.paints[4].stops.front().color : 0xff000000u;
    auto first = p.captured ? sample.stops.front().color : base;
    auto ink=[&](uint32_t source,uint32_t declared){
        return monochrome==svg_asset::none?tinted(source,base,declared,p.alpha)
            :rgb(monochrome,BYTE(std::round((source>>24)*p.alpha)));
    };
    if (p.fill) {
        if (!sample.kind || sample.stops.size() < 2) {
            SolidBrush b(ink(first,p.ink));
            g.FillPath(&b, &path);
        } else {
            ScopedGraphicsState state(g);
            g.SetClip(&path, CombineModeIntersect);
            RadialGradientBrush brush;
            for (auto &s : sample.stops) {
                brush.stops.push_back(float(s.at));
                brush.colors.push_back(ink(s.color,p.ink));
            }
            bool radial = sample.kind == 2;
            if (radial) {
                float rx = std::max(.001f, box.Width / 2), ry = std::max(.001f, box.Height / 2);
                g.TranslateTransform(box.X + rx, box.Y + ry);
                g.ScaleTransform(rx, ry);
                auto f = sample.start * 2 - catmesh::V{1, 1};
                f = f * (.999 / std::max(.999, f.norm()));
                brush.from = {float(f.x), float(f.y)};
                brush.to = {0, 0};
                brush.radius =
                    float(std::clamp((sample.focus.x + sample.focus.y) / 2, 0., std::max(0., .999 - f.norm())));
            } else {
                auto xy = [&](catmesh::V p) {
                    return PointF(box.X + float(p.x) * box.Width, box.Y + float(p.y) * box.Height);
                };
                brush.from = xy(sample.start);
                brush.to = xy(sample.end);
            }
            gradient(g, brush, radial, &box);
        }
    }
    double width = p.width;
    if (p.captured && p.paints[4].width > 0)
        width *= sample.width / p.paints[4].width;
    if (p.stroke && width > 0) {
        Pen pen(ink(first,p.outline),float(width));
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPath(&pen, &path);
    }
}
struct CatExpression {
    unsigned ink=0x2A2320;
    float effortWidth=0.f;
    bool closed=false;
    const std::vector<int>* whiskers=nullptr;
};

// A warped outline is a moving silhouette, so a traced polyline shows every node as a corner:
// an ear spanning a dozen nodes reads as a straight edge with a chamfered tip and, where the
// ear root meets the cheek, a fold. Rounding the sharp turns before the spline gives the ear
// one continuous outer edge without flattening the tip or moving the straight runs.
inline void roundTurns(std::vector<PointF> &points,bool closed){
    const size_t n=points.size();
    if(n<4)return;
    float top=INFINITY;
    for(const auto &p:points)top=std::min(top,p.Y);
    // Two passes: the ear root was traced as a right-angled step, and one pass only halves it.
    for(int pass=0;pass<2;++pass){
        const std::vector<PointF> source=points;
        const auto at=[&](long i)->PointF{
            if(closed)return source[size_t((i%long(n)+long(n))%long(n))];
            return source[size_t(std::max(0L,std::min(long(n)-1,i)))];
        };
        for(size_t i=0;i<n;++i){
            const PointF b=source[i];
            if(b.Y<top+14.f)continue;
            const PointF a=at(long(i)-1),c=at(long(i)+1);
            // Leave an apex alone: the ear tip is meant to stay pointed.
            if(a.Y>b.Y&&c.Y>b.Y)continue;
            const PointF u{b.X-a.X,b.Y-a.Y},v{c.X-b.X,c.Y-b.Y};
            const float lu=std::hypot(u.X,u.Y),lv=std::hypot(v.X,v.Y);
            if(lu<.01f||lv<.01f)continue;
            const float turn=std::acos(std::clamp((u.X*v.X+u.Y*v.Y)/(lu*lv),-1.f,1.f))*57.29578f;
            const float k=std::clamp((turn-12.f)/40.f,0.f,1.f)*.55f;
            points[i]={b.X+(.5f*(a.X+c.X)-b.X)*k,b.Y+(.5f*(a.Y+c.Y)-b.Y)*k};
        }
    }
}

// A Catmull-Rom spline through the same warped points keeps the traced silhouette and leaves
// one continuous edge, which is what an ear needs while the head turns.
inline void smoothOutline(GraphicsPath &path,const std::vector<PointF> &points,bool closed){
    const size_t n=points.size();
    if(n<3){
        if(n)path.AddLines(points.data(),int(n));
        return;
    }
    std::vector<PointF> curve=points;
    roundTurns(curve,closed);
    const auto at=[&](long i)->PointF{
        if(closed)return curve[size_t((i%long(n)+long(n))%long(n))];
        return curve[size_t(std::max(0L,std::min(long(n)-1,i)))];
    };
    const size_t last=closed?n:n-1;
    // A corner keeps its own tangent on both sides, so a pointed ear tip stays pointed while
    // the long runs between corners come out as one continuous curve.
    std::vector<float> turn(n,0.f);
    for(size_t i=0;i<n;++i){
        const PointF b=curve[i],a=at(long(i)-1),c=at(long(i)+1);
        const PointF u{b.X-a.X,b.Y-a.Y},v{c.X-b.X,c.Y-b.Y};
        const float lu=std::hypot(u.X,u.Y),lv=std::hypot(v.X,v.Y);
        if(lu<.01f||lv<.01f)continue;
        turn[i]=std::acos(std::clamp((u.X*v.X+u.Y*v.Y)/(lu*lv),-1.f,1.f))*57.29578f;
    }
    const float share=1.f/6.f;
    for(size_t i=0;i<last;++i){
        const size_t ib=i,ic=(i+1)%n;
        const PointF a=at(long(i)-1),b=curve[ib],c=curve[ic],d=at(long(i)+2);
        const PointF out=turn[ib]>28.f?PointF{c.X-b.X,c.Y-b.Y}:PointF{c.X-a.X,c.Y-a.Y};
        const PointF in=turn[ic]>28.f?PointF{c.X-b.X,c.Y-b.Y}:PointF{d.X-b.X,d.Y-b.Y};
        const PointF c1{b.X+out.X*share,b.Y+out.Y*share};
        const PointF c2{c.X-in.X*share,c.Y-in.Y*share};
        path.AddBezier(b,c1,c2,c);
    }
}

class MeshDrawing {
    const catmesh::Model &model;
    catmesh::Frame frame;
    MeshPaths paths;
    struct TailLayer {
        int part;
        std::unique_ptr<GraphicsPath> path;
    };
    std::vector<TailLayer> tailLayers;
    void separateTail(int part, std::vector<PointF>& points, const catmesh::Motion& motion) {
        // The built-in coats, strokes and masks share the same hip landmark.
        // The short coat returns directly to the shoulder without a curled tip.
        const bool shortTail=points.size()==72;
        if(!shortTail && points.size()!=104 && points.size()!=105)return;
        constexpr size_t hip=48;
        const size_t back=shortTail?56:80;
        if(std::abs(points[hip].X-246)>4 || std::abs(points[hip].Y-275)>4)return;
        std::vector<PointF> tail(points.begin()+hip,points.begin()+back+1);
        // Close the root inside the coat. Moving the entire curve behind the
        // torso keeps the tip round as it disappears and emerges on the far side.
        tail.emplace_back(225.f,shortTail?222.f:251.f);
        tail.emplace_back(225.f,273.f);
        for(auto& point:tail){
            const double tip=catmesh::smooth((275.-point.Y)/(shortTail?40.:80.));
            const double side=std::clamp(motion.tailSide-.018*tip*motion.tailSpeed,-1.,1.);
            const double retreat=(1-std::abs(side))*(shortTail?26.:61.);
            // Turn edge-on only when the full curve is behind the torso.
            const double facing=2*catmesh::smooth(.5+side*4)-1;
            point.X=float(191.+facing*(point.X-191.-retreat));
        }
        auto layer=std::make_unique<GraphicsPath>();
        layer->AddLines(tail.data(),int(tail.size()));
        layer->CloseFigure();
        tailLayers.push_back({part,std::move(layer)});
        // A continuous back underneath the tail, including the clipping masks.
        points.erase(points.begin()+hip+1,points.begin()+back);
        if(shortTail)
            points.insert(points.begin()+hip+1,{{250,266},{252,256},{253,245},{252,233},{248,221}});
        else
            points.insert(points.begin()+hip+1,{{249,269},{251,262}});
    }
    std::vector<RectF> boxes;
    CatExpression expression;
    // The eye line of the finished mesh frame, as a unit direction. Head roll alone
    // is not enough: a diagonal pose bends the line away from it (the nine-view blend
    // adds its own tilt, up to ~10 degrees and even reversing the sign), so the two
    // posed eye boxes are the only reliable source for the marks' orientation.
    double lineCos=1,lineSin=0;
    void paintExpressionEye(Graphics& g,int i) const {
        const auto& box=boxes[i];
        const float x=box.X+box.Width*.5f,y=box.Y+box.Height*.5f;
        const auto at=[&](float u,float v){
            return PointF(float(x+u*lineCos-v*lineSin),float(y+u*lineSin+v*lineCos));
        };
        const float width=std::min(expression.closed?2.2f:expression.effortWidth,
                                   .35f*std::min(box.Width,box.Height));
        if(width<=0.f)return;
        Pen pen(rgb(expression.ink),width);
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        GraphicsPath mark;
        const float dx=std::min(box.Width*.36f,expression.closed?17.f:14.f);
        const float dy=std::min(box.Height*.25f,expression.closed?5.f:9.f);
        if(expression.closed){
            mark.AddBezier(at(-dx,0.f),at(-dx*.47f,dy),at(dx*.47f,dy),at(dx,0.f));
        }else{
            const auto &part = model.parts[i];
            const auto &group = model.names[part.parent];
            const auto side = std::string_view(group).substr(group.find_last_of('_')+1);
            // Bind the point to the authored eye. A turned face can put both
            // eyes on the same side of the head pivot.
            float direction = side=="left" ? 1.f : -1.f;
            if (side!="left" && side!="right") {
                double left=INFINITY,right=-INFINITY;
                for (const auto &path:part.paths)
                    for (auto point:path.points) {
                        left=std::min(left,point.x);
                        right=std::max(right,point.x);
                    }
                direction=(left+right)*.5<catmesh::mirrorAxis?1.f:-1.f;
            }
            const float inward=dx*direction*(catmesh::mirroredPart(model,frame,i)?-1.f:1.f);
            const PointF points[]={at(-inward,-dy),at(inward,0.f),at(-inward,dy)};
            mark.AddLines(points,3);
        }
        g.DrawPath(&pen,&mark);
    }
    static bool extendsFromTorso(const catmesh::Part &part) {
        // Classify rest geometry so a turn or tail swing cannot move a part into the mask.
        constexpr catmesh::Pose rest;
        bool reachesTorso = false;
        for (const auto &path : part.paths)
            for (auto point : path.points) {
                if (point.y < rest.pivot.y)
                    return false;
                reachesTorso |= point.y >= rest.headBottom;
            }
        return reachesTorso;
    }
    void paint(Graphics &g, int i,unsigned monochrome=svg_asset::none) const {
        auto &p = model.parts[i];
        int c = frame.shapes[i].clip;
        const bool mirrored=catmesh::mirroredPart(model,frame,i);
        auto draw = [&] { paintMesh(g,*paths[i],p,frame.cell,boxes[i],monochrome,mirrored); };
        if (c < 0 || model.clips[c].simple) {
            if (simpleClip(g, model, paths, c))
                draw();
        } else
            compoundClip(g, model, paths, c, boxes[i], draw);
    }

  public:
    // `gaze` names shapes that carry the hat's own face, and `gazeShift` slides them before
    // the outline is built, so the eyes move as geometry instead of riding a transform that
    // a clip could take back. Everything else keeps the position the mesh stores.
    using VertexWarp = std::function<PointF(int part,catmesh::V rest,catmesh::V posed)>;
    MeshDrawing(const catmesh::Model &m, catmesh::V angle, const catmesh::Motion &motion = {},
                bool hideArms = false, const catmesh::Pose &pose = {},
                const std::vector<int> &gaze = {}, catmesh::V gazeShift = {}, CatExpression expression = {},
                const std::vector<int> &warpParts = {}, const VertexWarp &warp = {},
                bool smoothWarped = true, const std::vector<int> &subdivideWarpParts = {})
        : model(m), frame(catmesh::evaluate(m, angle, motion, hideArms)), paths(m.parts.size()),
          boxes(m.parts.size()),expression(expression),lineCos(pose.cosRoll),lineSin(pose.sinRoll) {
        catmesh::applyPose(frame, pose);
        auto gazes = [&](int part) {
            for (int p : gaze)
                if (p == part)
                    return true;
            return false;
        };
        for (auto &shape : frame.shapes) {
            if (shape.lines.empty())
                continue;
            int i = shape.part;
            auto &p = m.parts[i];
            paths[i] = std::make_unique<GraphicsPath>();
            auto &path = *paths[i];
            path.SetFillMode(p.winding ? FillModeWinding : FillModeAlternate);
            float l = INFINITY, t = INFINITY, r = -INFINITY, b = -INFINITY;
            const bool deform = warp && std::find(warpParts.begin(),warpParts.end(),i)!=warpParts.end();
            const bool subdivide = deform &&
                std::find(subdivideWarpParts.begin(),subdivideWarpParts.end(),i)!=subdivideWarpParts.end();
            const bool mirrored = catmesh::mirroredPart(m, frame, i);
            for (size_t j = 0; j < shape.lines.size(); ++j) {
                path.StartFigure();
                std::vector<PointF> points;
                const bool shift = gazes(i);
                const auto appendWarpEdge = [&](size_t from, size_t to) {
                    const auto &rest = p.paths[j].points;
                    const auto &posed = shape.lines[j];
                    const auto span = rest[to]-rest[from];
                    // Sparse stalk strokes and fills must sample the same curved edge.
                    const int steps = int(std::ceil(std::min(span.norm()/6.,16.)));
                    for (int k=1;k<steps;++k) {
                        const double t = double(k)/steps;
                        auto pt = warp(i, rest[from]+span*t, posed[from]+(posed[to]-posed[from])*t);
                        if (shift) {
                            pt.X += float(gazeShift.x);
                            pt.Y += float(gazeShift.y);
                        }
                        points.push_back(pt);
                    }
                };
                for (size_t k=0;k<shape.lines[j].size();++k) {
                    if(subdivide && k>0)appendWarpEdge(k-1,k);
                    const auto v=shape.lines[j][k];
                    const auto rest=p.paths[j].points[k];
                    const auto vertex=deform?warp(i,rest,v):PointF(float(v.x),float(v.y));
                    float x=vertex.X,y=vertex.Y;
                    if (shift) {
                        x += float(gazeShift.x);
                        y += float(gazeShift.y);
                    }
                    // The fill's gradient is mapped through this box, so a warp must not move it:
                    // an ear sway would rescale a soft-shaded coat and repaint the whole head.
                    // Keep the box on the undeformed shape; only the outline follows the warp.
                    // A reflected frame draws that shape at 2*axis-x, so the rest-space box has
                    // to come across with it or the paint would map to the side it came from.
                    const float bx=deform?float(mirrored?2*catmesh::mirrorAxis-rest.x:rest.x):x, by=deform?float(rest.y):y;
                    l = std::min(l, bx);
                    t = std::min(t, by);
                    r = std::max(r, bx);
                    b = std::max(b, by);
                    points.emplace_back(x, y);
                }
                if(subdivide && p.paths[j].closed && shape.lines[j].size()>1)
                    appendWarpEdge(shape.lines[j].size()-1,0);
                if(p.paths[j].skinned)separateTail(i,points,motion);
                if(deform&&smoothWarped)smoothOutline(path,points,p.paths[j].closed);
                else path.AddLines(points.data(), int(points.size()));
                if (p.paths[j].closed)
                    path.CloseFigure();
            }
            boxes[i] = {l, t, r - l, b - t};
        }
        // Take the eye line from the two finished eye boxes. Every spring, the
        // nine-view blend and the pose have already been baked into these centres,
        // so a diagonal turn tilts the marks by exactly the amount the face does.
        int marks[2] = {-1,-1};
        int count = 0;
        for (size_t i = 0; i < model.parts.size() && count < 2; ++i)
            if (model.parts[i].effortMark && paths[i])
                marks[count++] = int(i);
        if (count == 2) {
            const auto &a = boxes[marks[0]], &b = boxes[marks[1]];
            double ux = (b.X+b.Width*.5) - (a.X+a.Width*.5);
            double uy = (b.Y+b.Height*.5) - (a.Y+a.Height*.5);
            if (ux < 0) { ux = -ux; uy = -uy; } // keep +x as the marks' u axis
            const double len = std::hypot(ux,uy);
            if (ux > .3*len) { lineCos = ux/len; lineSin = uy/len; }
        }
    }
    bool hasPart(int part) const {
        return part >= 0 && part < int(paths.size()) && paths[part];
    }
    bool clipToPart(Graphics &g,int part) const {
        if(!hasPart(part))return false;
        g.SetClip(paths[part].get(),CombineModeIntersect);
        return true;
    }

    // The hat's own painted area in the same coordinates. A hood hands it down so the wearer
    // can be kept inside it: an ear that reaches past the hat's outline must not show.
    void silhouette(GraphicsPath &path) const {
        // Only what the hat actually paints: preview and hidden shapes would make the area
        // far larger than the hat and let the wearer show through again.
        for (int i : frame.order) {
            const auto &p = model.parts[i];
            if (p.preview || !p.visible || !paths[i])
                continue;
            path.AddPath(paths[i].get(), FALSE);
        }
        path.SetFillMode(FillModeWinding);
    }
    void draw(Graphics &g, catmesh::Pass pass = catmesh::Pass::front, int begin = 0, int end = INT_MAX,
              const GraphicsPath *headClip = nullptr, const std::vector<int> *aboveHat = nullptr) const {
        for(const auto& layer:tailLayers){
            const int i=layer.part;
            const auto& p=model.parts[i];
            if(p.pass==pass && i>=begin && i<end && p.role!=6 && frame.shapes[i].visible)
                paintMesh(g,*layer.path,p,frame.cell,boxes[i],svg_asset::none,
                          catmesh::mirroredPart(model,frame,i));
        }
        for (int i : frame.order) {
            auto &p = model.parts[i];
            if (p.pass != pass || i < begin || i >= end)
                continue;
            if (aboveHat && std::find(aboveHat->begin(),aboveHat->end(),i)!=aboveHat->end())
                continue;
            ScopedGraphicsState state(g);
            if (headClip && !p.arm && !extendsFromTorso(p))
                g.SetClip(headClip, CombineModeIntersect);
            if((expression.closed||expression.effortWidth>0.f)&&p.effortEye){
                if(p.effortMark)paintExpressionEye(g,i);
            }else{
                const auto* whiskers=expression.whiskers;
                const bool tint=expression.effortWidth>0.f&&whiskers&&
                    std::find(whiskers->begin(),whiskers->end(),i)!=whiskers->end();
                paint(g,i,tint?expression.ink:svg_asset::none);
            }
        }
    }
    // Paints one shape outside its usual pass. A hood's face opening can cut its outer layer
    // away without cutting the lining behind it, and that lining lives in the back pass:
    // drawn there it ends up under the wearer, so the opening would show skin instead of the
    // inside of the hat. The front pass repeats it just before the layer it belongs to.
    void drawPart(Graphics &g, int part) const {
        if (!hasPart(part))
            return;
        ScopedGraphicsState state(g);
        paint(g, part);
    }
    // One front pass, with the backing under it. Every caller that paints a hat's near layer
    // goes through here so no hat ends up with a hole showing what the wearer is wearing.
    void drawFront(Graphics &g, int backing) const {
        if (backing >= 0)
            drawPart(g, backing);
        draw(g, catmesh::Pass::front);
    }
};
} // namespace art
