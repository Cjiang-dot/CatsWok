#pragma once
#include "art_primitives.h"
#include "core/catmesh_runtime.h"
#include "svg_asset.h"
#include <climits>
#include <cstring>
#include <memory>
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

  public:
    MeshDrawing(const catmesh::Model &m, catmesh::V angle, const catmesh::Motion &motion = {},
                bool hideArms = false)
        : model(m), frame(catmesh::evaluate(m, angle, motion, hideArms)), paths(m.parts.size()),
          boxes(m.parts.size()) {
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
                for (auto v : shape.lines[j]) {
                    float x = float(v.x), y = float(v.y);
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
    void draw(Graphics &g, catmesh::Pass pass = catmesh::Pass::front, int begin = 0, int end = INT_MAX) const {
        for (int i : frame.order) {
            auto &p = model.parts[i];
            if (p.pass != pass || i < begin || i >= end)
                continue;
            ScopedGraphicsState state(g);
            int c = frame.shapes[i].clip;
            auto draw = [&] { paintMesh(g, *paths[i], p, frame.cell, boxes[i]); };
            if (c < 0 || model.clips[c].simple) {
                if (simpleClip(g, model, paths, c))
                    draw();
            } else
                compoundClip(g, model, paths, c, boxes[i], draw);
        }
    }
};
} // namespace art
