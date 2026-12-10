#pragma once
#include "art_primitives.h"
#include "core/catmesh_runtime.h"
#include "svg_asset.h"
#include <climits>
#include <cstring>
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
                      RectF box) {
    auto sample = p.captured ? cell.sample(p.paints, catmesh::blend) : catmesh::Paint{};
    auto base = p.captured ? p.paints[4].stops.front().color : 0xff000000u;
    auto first = p.captured ? sample.stops.front().color : base;
    if (p.fill) {
        if (!sample.kind || sample.stops.size() < 2) {
            SolidBrush b(tinted(first, base, p.ink, p.alpha));
            g.FillPath(&b, &path);
        } else {
            ScopedGraphicsState state(g);
            g.SetClip(&path, CombineModeIntersect);
            RadialGradientBrush brush;
            for (auto &s : sample.stops) {
                brush.stops.push_back(float(s.at));
                brush.colors.push_back(tinted(s.color, base, p.ink, p.alpha));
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
            gradient(g, brush, radial);
        }
    }
    double width = p.width;
    if (p.captured && p.paints[4].width > 0)
        width *= sample.width / p.paints[4].width;
    if (p.stroke && width > 0) {
        Pen pen(tinted(first, base, p.outline, p.alpha), float(width));
        pen.SetStartCap(LineCapRound);
        pen.SetEndCap(LineCapRound);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPath(&pen, &path);
    }
}
class MeshDrawing {
    const catmesh::Model &model;
    catmesh::Frame frame;
    MeshPaths paths;
    std::vector<RectF> boxes;
    float effortWidth, faceCenter;
    void paintEffortEye(Graphics& g,int i) const {
        const auto& box=boxes[i];
        const float x=box.X+box.Width*.5f,y=box.Y+box.Height*.5f;
        const float dx=std::clamp(box.Width*.38f,5.f,14.f)*(x<faceCenter?1.f:-1.f);
        const float dy=std::clamp(box.Height*.27f,4.f,9.f);
        for(float rise:{-dy,dy}){
            line(g,0x49342D,effortWidth+1.8f,x-dx,y+rise,x+dx,y);
            line(g,0xFFE1A5,effortWidth,x-dx,y+rise,x+dx,y);
        }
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
    void paint(Graphics &g, int i) const {
        auto &p = model.parts[i];
        int c = frame.shapes[i].clip;
        auto draw = [&] { paintMesh(g, *paths[i], p, frame.cell, boxes[i]); };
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
    MeshDrawing(const catmesh::Model &m, catmesh::V angle, const catmesh::Motion &motion = {},
                bool hideArms = false, const catmesh::Pose &pose = {},
                const std::vector<int> &gaze = {}, catmesh::V gazeShift = {}, float effort = 0)
        : model(m), frame(catmesh::evaluate(m, angle, motion, hideArms)), paths(m.parts.size()),
          boxes(m.parts.size()),effortWidth(effort),faceCenter(float(pose.pivot.x+pose.dx)) {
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
            for (size_t j = 0; j < shape.lines.size(); ++j) {
                path.StartFigure();
                std::vector<PointF> points;
                const bool shift = gazes(i);
                for (auto v : shape.lines[j]) {
                    float x = float(v.x), y = float(v.y);
                    if (shift) {
                        x += float(gazeShift.x);
                        y += float(gazeShift.y);
                    }
                    l = std::min(l, x);
                    t = std::min(t, y);
                    r = std::max(r, x);
                    b = std::max(b, y);
                    points.emplace_back(x, y);
                }
                path.AddLines(points.data(), int(points.size()));
                if (p.paths[j].closed)
                    path.CloseFigure();
            }
            boxes[i] = {l, t, r - l, b - t};
        }
    }
    bool hasPart(int part) const {
        return part >= 0 && part < int(paths.size()) && paths[part];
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
              const GraphicsPath *headClip = nullptr) const {
        for (int i : frame.order) {
            auto &p = model.parts[i];
            if (p.pass != pass || i < begin || i >= end)
                continue;
            ScopedGraphicsState state(g);
            if (headClip && !p.arm && !extendsFromTorso(p))
                g.SetClip(headClip, CombineModeIntersect);
            if(effortWidth>0 && p.effortEye){
                if(p.effortMark)paintEffortEye(g,i);
            }else
                paint(g, i);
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
