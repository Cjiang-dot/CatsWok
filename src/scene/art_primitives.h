#pragma once
#include "drawing.h"
#include "core/wok_motion.h"
#include <utility>

namespace art {
using namespace drawing;
inline Color rgb(unsigned value, BYTE alpha = 255) {
    return Color(alpha, BYTE(value >> 16), BYTE(value >> 8), BYTE(value));
}

inline void oval(Graphics& g, unsigned c, float x, float y, float w, float h, BYTE alpha = 255) {
    SolidBrush brush(rgb(c, alpha));
    g.FillEllipse(&brush, x, y, w, h);
}

inline void roundBox(Graphics& g, unsigned c, float x, float y, float w, float h, float radius) {
    GraphicsPath path;
    float d = radius * 2;
    path.AddArc(x, y, d, d, 180, 90);
    path.AddArc(x + w - d, y, d, d, 270, 90);
    path.AddArc(x + w - d, y + h - d, d, d, 0, 90);
    path.AddArc(x, y + h - d, d, d, 90, 90);
    path.CloseFigure();
    SolidBrush brush(rgb(c));
    g.FillPath(&brush, &path);
}

inline void line(Graphics& g, unsigned c, float width, float x, float y, float x2, float y2, BYTE alpha=255) {
    Pen pen(rgb(c,alpha), width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawLine(&pen, x, y, x2, y2);
}

inline void curve(Graphics& g, unsigned c, float width, PointF a, PointF b, PointF d, PointF e) {
    Pen pen(rgb(c), width);
    pen.SetStartCap(LineCapRound);
    pen.SetEndCap(LineCapRound);
    g.DrawBezier(&pen, a, b, d, e);
}

constexpr unsigned ink = 0x181719;
constexpr unsigned fur = 0x1C181E, furOutline = 0x050405;
constexpr unsigned milk = 0xFFF9EC;
constexpr float iso = kitchen::kitchenIso;

inline void shape(Graphics& g, GraphicsPath& path, unsigned fill, unsigned stroke = ink, float weight = 4) {
    path.CloseFigure();
    SolidBrush brush(rgb(fill));
    g.FillPath(&brush, &path);
    if (weight > 0) {
        Pen pen(rgb(stroke), weight);
        pen.SetLineJoin(LineJoinRound);
        g.DrawPath(&pen, &path);
    }
}

using Motion = kitchen::Motion;

// Restores the backend's matching transform and clip when the drawing scope ends.
class ScopedGraphicsState {
public:
    explicit ScopedGraphicsState(Graphics& graphics) : graphics_(graphics), saved_(graphics.Save()) {}
    ~ScopedGraphicsState() { graphics_.Restore(saved_); }
    ScopedGraphicsState(const ScopedGraphicsState&) = delete;
    ScopedGraphicsState& operator=(const ScopedGraphicsState&) = delete;

private:
    Graphics& graphics_;
    decltype(std::declval<Graphics&>().Save()) saved_;
};
}
