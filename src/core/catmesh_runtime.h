#pragma once
#include "character.h"
#include "json_min.h"
#include <functional>
#include <numeric>
#include <set>

// All name resolution, triangulation and rest-space binding happens on import.
namespace catmesh {
using json_min::require;
using J = json_min::Value;
struct V {
    double x = 0, y = 0;
    V operator+(V b) const { return {x + b.x, y + b.y}; }
    V operator-(V b) const { return {x - b.x, y - b.y}; }
    V operator*(double s) const { return {x * s, y * s}; }
    double norm() const { return std::hypot(x, y); }
};
inline V point(const J &v) {
    auto &a = v.list(2, 2);
    return {a[0].real(), a[1].real()};
}
inline double cross(V a, V b) {
    return a.x * b.y - a.y * b.x;
}
inline double smooth(double t) {
    t = std::clamp(t, 0., 1.);
    return t * t * (3 - 2 * t);
}
inline V grid(int i) {
    return {double(i % 3 - 1), double(i / 3 - 1)};
}
struct Cell {
    int i, nearest;
    V at;
    double u, v;
    explicit Cell(V a)
        : i((a.x >= 0) + 3 * (a.y >= 0)),
          nearest(4 + int(std::round(std::clamp(a.x, -1., 1.))) + 3 * int(std::round(std::clamp(a.y, -1., 1.)))),
          at(a), u(smooth(a.x - grid(i).x)), v(smooth(a.y - grid(i).y)) {}
    // Biquadratic blend across the nine view samples. It reproduces every sample
    // exactly, so the canonical poses are untouched, but the in-between curve stays
    // smooth instead of pinning its speed at each view the way smoothstep did.
    V curved(const std::array<V, 9> &p) const {
        auto basis = [](double t, int k) {
            return k < 0 ? t * (t - 1) * .5 : k > 0 ? t * (t + 1) * .5 : 1 - t * t;
        };
        V r{};
        for (int k = -1; k <= 1; ++k)
            for (int j = -1; j <= 1; ++j)
                r = r + p[(k + 1) * 3 + j + 1] * (basis(at.x, j) * basis(at.y, k));
        return r;
    }
    template <class T, class Mix> T sample(const std::array<T, 9> &p, Mix mix) const {
        return mix(mix(p[i], p[i + 1], u), mix(p[i + 3], p[i + 4], u), v);
    }
    V offset(const std::array<V, 9> &p) const {
        return sample(p, [](V a, V b, double t) { return a + (b - a) * t; });
    }
};
using Tri = std::array<int, 3>;
struct Binding {
    Tri ids{};
    std::array<double, 3> weights{};
    V apply(const std::vector<V> &values) const {
        V r{};
        for (int i = 0; i < 3; i++)
            r = r + values[ids[i]] * weights[i];
        return r;
    }
};
inline Binding locate(const std::vector<V> &v, const std::vector<Tri> &faces, V p) {
    double best = -INFINITY;
    Binding b;
    for (auto f : faces) {
        auto a = v[f[0]], x = v[f[1]] - a, y = v[f[2]] - a;
        double d = cross(x, y);
        if (std::abs(d) < 1e-9)
            continue;
        double j = cross(p - a, y) / d, k = cross(x, p - a) / d, i = 1 - j - k, s = std::min({i, j, k});
        if (s > best) {
            b = {f, {i, j, k}};
            best = s;
        }
        if (s >= -.0001)
            break;
    }
    require(std::isfinite(best), "degenerate mesh");
    if (best < -.0001) {
        double sum = 0;
        for (auto &w : b.weights)
            sum += (w = std::max(w, 0.));
        for (auto &w : b.weights)
            w /= sum;
    }
    return b;
}
inline std::vector<Tri> triangulate(std::vector<V> p) {
    int n = int(p.size());
    p.insert(p.end(), {{-64, -40}, {64, -40}, {0, 64}});
    std::vector<Tri> faces{{n, n + 1, n + 2}};
    for (int i = 0; i < n; i++) {
        std::vector<std::pair<int, int>> edges;
        faces.erase(std::remove_if(faces.begin(), faces.end(),
                                   [&](Tri t) {
                                       auto a = p[t[0]] - p[i], b = p[t[1]] - p[i], c = p[t[2]] - p[i];
                                       auto sq = [](V v) { return v.x * v.x + v.y * v.y; };
                                       double u = sq(a) * cross(b, c), v = sq(b) * cross(a, c),
                                              w = sq(c) * cross(a, b);
                                       if (u - v + w <= 1e-11 * (std::abs(u) + std::abs(v) + std::abs(w) + 1))
                                           return false;
                                       for (int j = 0; j < 3; ++j) {
                                           int l = t[j], r = t[(j + 1) % 3];
                                           auto it = std::find(edges.begin(), edges.end(), std::make_pair(r, l));
                                           if (it == edges.end())
                                               edges.emplace_back(l, r);
                                           else
                                               edges.erase(it);
                                       }
                                       return true;
                                   }),
                    faces.end());
        for (auto [a, b] : edges) {
            double area = cross(p[b] - p[a], p[i] - p[a]);
            if (std::abs(area) > 1e-9)
                faces.push_back(area > 0 ? Tri{a, b, i} : Tri{b, a, i});
        }
    }
    faces.erase(std::remove_if(faces.begin(), faces.end(),
                               [&](Tri t) { return *std::max_element(t.begin(), t.end()) >= n; }),
                faces.end());
    return faces;
}
struct Transform {
    V origin;
    double angle = 0;
    V rotate(V p) const {
        double c = std::cos(angle), s = std::sin(angle);
        return {p.x * c - p.y * s, p.y * c + p.x * s};
    }
    V apply(V p) const { return origin + rotate(p); }
    Transform child(Transform t) const { return {apply(t.origin), angle + t.angle}; }
};
constexpr double rad = 3.141592653589793 / 180.;
struct Bone {
    int parent = -1;
    Transform local, rest;
    // Segment length, kept so the tail chain can be measured in rest space.
    double length = 0;
    bool active = false;
    // Bones named tail* form the cat's tail chain. They follow the pose's own tail phase
    // instead of the fixed idle rate, so banging the wok and hunting speed the sway up.
    bool tail = false;
    // The santa hat borrows this spring solver but hangs from its tip: it has no idle
    // flutter, only the lag of a real head turn, so it returns to the drawn droop at rest.
    bool hat = false;
    double stiffness = 0, damping = 0, limit = 0, drive = 0, phase = 0;
};
struct Spring {
    double angle = 0, speed = 0;
};
struct Motion {
    std::vector<Spring> states;
    V last;
    bool started = false;
    // Phase and extra swing for tail bones, fed from the cat pose each frame. Hats, woks and
    // spatulas leave both at zero and keep the fixed idle below, so nothing else changes.
    double tail = 0, tailSwing = 0;
    // Non-tail physics bones are the apple-leaf chain. The old 16x velocity gain and 2.4/1.6
    // degree idles made its four segments whip around and wobble out of order. Scaled down
    // here so the leaf drifts; tail bones keep their own branch and are untouched by these.
    static constexpr double leafGain = 6., leafIdleSlow = 1.4, leafIdleFast = .9;
    void step(const std::vector<Bone> &bones, V angle, double dt, double time, V acceleration = {},
              bool jumped = false) {
        if (states.size() != bones.size()) {
            states.assign(bones.size(), {});
            // Seed the idle sine so a freshly equipped leaf starts mid-sway instead of
            // creeping up from zero, which reads as the animation replaying from the start.
            for (size_t i = 0; i < bones.size(); ++i)
                if (bones[i].active && !bones[i].tail && !bones[i].hat)
                    states[i].angle = std::sin(time * .9 + bones[i].phase * .5) * leafIdleSlow;
            started = false;
        }
        V delta = started && !jumped ? angle - last : V{};
        last = angle;
        started = true;
        if (!(dt > 0) || !std::isfinite(time))
            return;
        double span = std::clamp(dt, 1. / 240, .05);
        int steps = int(std::ceil(span / .008));
        double h = span / steps;
        V velocity = delta * (1 / span) + acceleration;
        for (int j = 0; j < steps; ++j)
            for (size_t i = 0; i < bones.size(); ++i) {
                const auto &b = bones[i];
                if (!b.active)
                    continue;
                auto &s = states[i];
                double drive = cross(velocity, b.rest.rotate({1, 0}));
                double target = drive * b.drive * leafGain + std::sin(time * .9 + b.phase * .5) * leafIdleSlow +
                                std::sin(time * 2.3 + b.phase) * std::min(1., velocity.norm() / 1.5) * leafIdleFast;
                if (b.tail)
                    // Same two frequencies the vector cat drew its tail with, at the pose's
                    // phase: 1.85 rad/s at rest, up to ~4.7 while the wok is being banged. The
                    // tail keeps its own pair of frequencies, but the whole target - speed and
                    // both arcs - is half of the already trimmed 30% version, so the tip now
                    // travels under three units and reads as a breath rather than a wag.
                    target = drive * b.drive * 3 + std::sin(tail + b.phase) * (.77 + tailSwing * .385) +
                             std::sin(tail * 1.3 + b.phase) * (.245 + tailSwing * .1575);
                else if (b.hat)
                    // A hat's droop hangs from its tip and follows the head, with no idle
                    // flutter of its own. Without a turn it settles back to the drawn pose.
                    target = drive * b.drive * leafGain;
                if (b.parent >= 0)
                    target -= states[b.parent].speed * .05;
                s.speed = std::clamp(s.speed + ((target - s.angle) * b.stiffness - s.speed * b.damping) * h, -7200.,
                                     7200.);
                s.angle += s.speed * h;
                double over = std::abs(s.angle) - b.limit;
                if (b.limit > 0 && over > 0) {
                    double m = .15 * b.limit;
                    s.angle = std::copysign(b.limit + m * (1 - std::exp(-over / m)), s.angle);
                    s.speed *= .6;
                }
                if (!std::isfinite(s.angle) || !std::isfinite(s.speed))
                    s = {};
            }
    }
};
struct Stop {
    double at;
    uint32_t color;
};
struct Paint {
    int kind = 0;
    V start, end, focus;
    double width = 0;
    std::vector<Stop> stops;
};
inline Paint blend(const Paint &a, const Paint &b, double t) {
    if (t <= 0 || t >= 1 || a.kind != b.kind || a.stops.size() != b.stops.size())
        return t < .5 ? a : b;
    auto mix = [t](auto x, auto y) { return x + (y - x) * t; };
    Paint p{a.kind, mix(a.start, b.start), mix(a.end, b.end), mix(a.focus, b.focus), mix(a.width, b.width), {}};
    for (size_t i = 0; i < a.stops.size(); ++i) {
        auto x = a.stops[i], y = b.stops[i];
        uint32_t c = 0;
        for (int j = 0; j < 32; j += 8)
            c |= uint32_t(std::round(mix(double((x.color >> j) & 255), double((y.color >> j) & 255)))) << j;
        p.stops.push_back({mix(x.at, y.at), c});
    }
    return p;
}
struct Clip {
    int op = 0, left = -1, right = -1, mask = -1;
    bool simple = true;
};
struct Node {
    V rest, setup;
    std::array<V, 9> pose{};
    std::vector<std::pair<int, double>> weights;
};
struct Path {
    bool closed = false;
    std::vector<V> points;
    std::vector<Binding> bindings;
    // A path that sits on bones follows the chain itself: skin[j] lists the bones and
    // weights for point j, and an empty list leaves that point welded to the rest pose.
    // The outline's triangle grid cannot do this job, because it stitches slivers from
    // the tail clean across the back and would hand body points a share of the swing.
    bool skinned = false;
    std::vector<std::vector<std::pair<int, double>>> skin;
};
struct Key {
    bool set = false, visible = true, hasVisible = false, hasOrder = false, hasProjection = false;
    int order = 0;
    V projection;
    std::vector<V> offsets;
};
enum class Pass { hidden, behind, front };
enum class Split { body, automatic, front, back, groups };
struct Part {
    int parent = -1, role = 0, binding = 5, order = 0;
    Pass pass = Pass::front;
    bool groupBack = false, arm = false, preview = false, visible = true, winding = false, captured = false, fill = false,
         stroke = false, pupil = false;
    // 1 is the innermost eye layer, 2 the one it sits in, 3 the rim around both.
    int eyeRole = 0;
    bool effortEye = false, effortMark = false;
    uint32_t ink = 0, outline = 0;
    double width = 0, alpha = 1;
    std::array<Paint, 9> paints{};
    std::array<int, 9> clips{}, basis{};
    std::vector<Node> nodes;
    std::vector<Path> paths;
    std::vector<Key> keys;
    std::vector<V> angles;
    std::vector<Tri> faces;
};
struct Model {
    std::vector<Part> parts;
    std::vector<Bone> bones;
    std::vector<Clip> clips;
    // Declaration names in part order, so a manifest can point at one shape by name.
    std::vector<std::string> names;
    character::Bounds bounds;
    bool editorViewBlend = false;
};
struct Shape {
    int part = 0, order = 0, clip = -1, parent = -1, eyeRole = 0;
    bool visible = false, pupil = false;
    std::vector<std::vector<V>> lines;
};
struct Frame {
    Cell cell;
    std::vector<Shape> shapes;
    std::vector<int> order;
};
// Secondary pose layered over the nine-view blend. The vector cat gets these head
// springs from its projection; a mesh only stores view samples, so the same motion
// is applied afterwards to the band of points that sits in the head.
struct Pose {
    V pivot{191, 121};
    double cosRoll = 1, sinRoll = 0, dx = 0, dy = 0, squash = 0;
    double headTop = 150, headBottom = 195, bodyWeight = 0;
    // The vector cat slides its pupils toward the aim point, dilates them while it hunts
    // and blinks. A mesh eye is three stacked shapes, so the innermost one moves and the
    // two above it only close. eyeAimX and eyeAimY are the same -1..1 gaze springs the
    // vector cat reads, eyeGrow the radius change in pixels, eyeClose the lid from 0 to 1.
    double eyeAimX = 0, eyeAimY = 0, eyeGrow = 0, eyeClose = 0;
};
namespace detail {
struct EyeBox {
    double l = 1e9, t = 1e9, r = -1e9, b = -1e9;
    bool ok() const { return l <= r; }
    double cx() const { return (l + r) / 2; }
    double cy() const { return (t + b) / 2; }
    double rx() const { return (r - l) / 2; }
    double ry() const { return (b - t) / 2; }
};
} // namespace detail
inline void applyPose(Frame &f, const Pose &p) {
    if (p.cosRoll != 1 || p.sinRoll != 0 || p.dx || p.dy || p.squash)
        for (auto &s : f.shapes)
            for (auto &line : s.lines)
                for (auto &v : line) {
                    double w = std::clamp((p.headBottom - v.y) / (p.headBottom - p.headTop), 0., 1.);
                    w = p.bodyWeight + (1 - p.bodyWeight) * (w * w * (3 - 2 * w));
                    double x = v.x - p.pivot.x, y = v.y - p.pivot.y;
                    v = {p.pivot.x + w * p.dx + x * (1 - w + w * p.cosRoll) - y * w * p.sinRoll,
                         p.pivot.y + w * p.dy + x * w * p.sinRoll + y * (1 - w + w * p.cosRoll) + y * w * p.squash};
                }
    if (!p.eyeAimX && !p.eyeAimY && !p.eyeGrow && !p.eyeClose)
        return;
    // Measure every eye layer in this frame first. The pupil then travels by a share of
    // the room it actually has left in the direction it looks, so a foreshortened eye at
    // an extreme turn still presses against the iris the way the vector cat's does.
    std::vector<detail::EyeBox> boxes(f.shapes.size());
    for (size_t i = 0; i < f.shapes.size(); ++i) {
        if (!f.shapes[i].eyeRole)
            continue;
        for (auto &line : f.shapes[i].lines)
            for (auto &v : line) {
                boxes[i].l = std::min(boxes[i].l, v.x);
                boxes[i].t = std::min(boxes[i].t, v.y);
                boxes[i].r = std::max(boxes[i].r, v.x);
                boxes[i].b = std::max(boxes[i].b, v.y);
            }
    }
    const double close = 1 - std::clamp(p.eyeClose, 0., 1.) * .94;
    for (size_t i = 0; i < f.shapes.size(); ++i) {
        const int role = f.shapes[i].eyeRole;
        if (!role || !boxes[i].ok())
            continue;
        const auto &mine = boxes[i];
        // The whole eye closes about the rim, so every layer squashes toward one line.
        double cx = mine.cx(), cy = mine.cy();
        double sx = 0, sy = 0, scale = 1;
        for (size_t k = 0; k < f.shapes.size(); ++k) {
            if (!boxes[k].ok() || f.shapes[k].parent != f.shapes[i].parent || !f.shapes[k].eyeRole)
                continue;
            if (f.shapes[k].eyeRole == 3) {
                cx = boxes[k].cx();
                cy = boxes[k].cy();
            }
            // Only the pupil travels. Moving the iris too would thin the dark ring on one
            // side and double it on the other, which reads as a broken outline.
            if (role == 1 && f.shapes[k].eyeRole == 2) {
                const double grow = p.eyeGrow;
                scale = 1 + grow / std::max(1e-6, std::min(mine.rx(), mine.ry()));
                const double right = boxes[k].r - (mine.r + grow), left = (mine.l - grow) - boxes[k].l;
                const double down = boxes[k].b - (mine.b + grow), up = (mine.t - grow) - boxes[k].t;
                const double aimX = std::clamp(p.eyeAimX, -1., 1.), aimY = std::clamp(p.eyeAimY, -1., 1.);
                // Full gaze presses the pupil against the iris but always leaves a sliver
                // of colour, the way the vector cat's does. A fixed share would eat that
                // sliver once an extreme turn has squeezed the room down to a pixel or two.
                constexpr double sliver = 1.2;
                sx = aimX > 0 ? aimX * std::max(0., right - sliver) : aimX * std::max(0., left - sliver);
                sy = aimY > 0 ? aimY * std::max(0., down - sliver) : aimY * std::max(0., up - sliver);
            }
        }
        for (auto &line : f.shapes[i].lines)
            for (auto &v : line)
                // Dilate about the layer's own centre, then squash toward the rim's line.
                v = {mine.cx() + (v.x - mine.cx()) * scale + sx, cy + (v.y - mine.cy()) * scale * close + sy};
    }
}
inline V surface(int binding, V a, V p) {
    double cy = std::cos(a.x * .576), sy = std::sin(a.x * .576), cp = std::cos(a.y * .285),
           sp = std::sin(a.y * .285);
    V origin{191 + a.x * 4.5, 121 + a.y * 3.6};
    auto project = [=](double x, double y, double z) {
        return origin + V{x * cy + z * sy, y * cp + (z * cy - x * sy) * sp};
    };
    constexpr double w = 102.4, h = 73, d = 84;
    double xx = w * w * cy * cy + d * d * sy * sy, xy = (d * d - w * w) * cy * sy * sp,
           yy = w * w * sy * sy * sp * sp + h * h * cp * cp + d * d * cy * cy * sp * sp;
    double det = std::sqrt(std::max(.001, xx * yy - xy * xy)), scale = std::sqrt(xx + yy + 2 * det);
    auto shell = [=](double x, double y) {
        auto q = origin + V{((xx + det) * x / w + xy * y / h) / scale, (xy * x / w + (yy + det) * y / h) / scale};
        return q + (project(x, y, -12) - q) * smooth((-39 - y) / 55);
    };
    double x = (p.x - 360) * .4, y = (p.y - 458) * .4;
    if (!binding)
        return shell(x, y);
    if (binding == 1)
        return project(x, y, 58 * std::sqrt(std::max(0., 1 - x * x / (82 * 82) - y * y / (62 * 62))));
    if (binding == 2) {
        auto q = project(x, y, 26);
        return q + (shell(x, y) - q) * smooth((-3 - y) / 50);
    }
    double along = std::clamp(((x - 3) * 52 - (y + 77) * 38) / (52 * 52 + 38 * 38), 0., 1.);
    return project(x, y, -12 + (binding == 4 ? 7 * std::sin(along * 180 * rad) : 0)) + shell(0, -72.4) -
           project(0, -72.4, -12);
}
inline V baseProjection(const Part &p, V angle, V point, bool editorViewBlend) {
    std::array<V, 9> changes{};
    for (int j = 0; j < 9; ++j)
        if (j != p.basis[j])
            changes[j] = surface(p.binding, grid(p.basis[j]), point) - surface(p.binding, grid(j), point);
    const Cell cell(angle);
    return surface(p.binding, angle, point) + (editorViewBlend ? cell.offset(changes) : cell.curved(changes));
}
inline Frame evaluate(const Model &m, V angle, const Motion &motion = {}, bool hideArms = false) {
    // The nine stored views cover -1 to 1. A stiffer follow spring overshoots its aim a
    // little, so leave room past the edge for that settle instead of stopping dead.
    const double limit = m.editorViewBlend ? 1. : 1.12;
    angle = {std::clamp(angle.x, -limit, limit), std::clamp(angle.y, -limit, limit)};
    Frame out{Cell(angle), std::vector<Shape>(m.parts.size()), {}};
    std::vector<Transform> world;
    for (size_t i = 0; i < m.bones.size(); ++i) {
        auto &b = m.bones[i];
        auto t = b.local;
        if (i < motion.states.size())
            t.angle += motion.states[i].angle * rad;
        world.push_back(b.parent < 0 ? t : world[b.parent].child(t));
    }
    for (size_t i = 0; i < m.parts.size(); ++i) {
        const auto &p = m.parts[i];
        auto &s = out.shapes[i];
        s.part = int(i);
        s.visible = p.visible;
        s.pupil = p.pupil;
        s.eyeRole = p.eyeRole;
        s.parent = p.parent;
        s.order = p.order;
        s.clip = p.clips[out.cell.nearest];
        double dv = 1e9, do_ = 1e9;
        for (int j = 0; j < 9; ++j)
            dv = std::min(dv, (angle - grid(j)).norm());
        do_ = dv;
        for (size_t j = 0; j < p.keys.size(); ++j) {
            auto &k = p.keys[j];
            double d = (angle - p.angles[j]).norm();
            if (k.hasVisible && d <= dv + (j < 9 ? 0 : -1e-7)) {
                s.visible = k.visible;
                dv = d;
            }
            if (k.hasOrder && d <= do_ + (j < 9 ? 0 : -1e-7)) {
                s.order = k.order;
                do_ = d;
            }
        }
    }
    for (size_t i = 0; i < m.parts.size(); ++i) {
        auto &p = m.parts[i];
        auto &s = out.shapes[i];
        for (int j = p.parent; j >= 0; j = m.parts[j].parent)
            s.visible &= out.shapes[j].visible;
        if (p.role == 5)
            continue;
        if (p.role != 6) {
            if (!s.visible || p.pass == Pass::hidden || (hideArms && p.arm))
                continue;
            out.order.push_back(int(i));
        }
        Binding keys;
        if (!p.faces.empty())
            keys = locate(p.angles, p.faces, angle);
        auto project = [&](V v) {
            if (p.binding == 5)
                return v;
            V q = baseProjection(p, angle, v, m.editorViewBlend);
            for (int j = 0; j < 3; ++j) {
                int k = keys.ids[j];
                auto &key = p.keys[k];
                if (keys.weights[j] > 0 && key.hasProjection)
                    q = q + (baseProjection(p, key.projection, v, m.editorViewBlend) -
                             baseProjection(p, p.angles[k], v, m.editorViewBlend)) *
                                keys.weights[j];
            }
            return q;
        };
        std::vector<V> offsets;
        for (auto &n : p.nodes) {
            V v = n.rest + n.setup, bent{};
            double total = 0;
            for (auto [k, w] : n.weights) {
                auto &b = m.bones[k];
                bent =
                    bent +
                    (world[k].origin + Transform{{}, world[k].angle - b.rest.angle}.rotate(v - b.rest.origin)) * w;
                total += w;
            }
            const auto viewOffset = m.editorViewBlend ? out.cell.offset(n.pose) : out.cell.curved(n.pose);
            V q = project(total > 0 ? bent * (1 / total) : v) + viewOffset;
            for (int j = 0; j < 3; ++j) {
                auto &k = p.keys[keys.ids[j]];
                if (!k.offsets.empty())
                    q = q + k.offsets[offsets.size()] * keys.weights[j];
            }
            offsets.push_back(q - project(n.rest));
        }
        for (auto &path : p.paths) {
            auto &line = s.lines.emplace_back();
            line.reserve(path.points.size());
            for (size_t j = 0; j < path.points.size(); ++j) {
                if (!path.skinned) {
                    line.push_back(project(path.points[j]) + path.bindings[j].apply(offsets));
                    continue;
                }
                // A skinned point rides the bone chain straight from rest space, so no
                // share of the tail swing can leak into the body through the grid.
                const V at = path.points[j];
                V bent{};
                double held = 0;
                for (auto [k, w] : path.skin[j]) {
                    const auto &b = m.bones[k];
                    bent = bent + (world[k].origin + Transform{{}, world[k].angle - b.rest.angle}.rotate(at - b.rest.origin)) * w;
                    held += w;
                }
                line.push_back(project(bent + at * (1 - held)));
            }
            if (!path.skinned || line.size() < 5)
                continue;
            // Share the bend between neighbours. Blending bones can only hand over so
            // smoothly between three straight segments; two averaging passes over the
            // displacement (never over the rest shape) erase the last facets the joints leave
            // behind. A still tail has zero displacement, so a static pose is bit-identical.
            size_t lo = line.size(), hi = 0;
            for (size_t j = 0; j < path.skin.size(); ++j)
                if (!path.skin[j].empty()) {
                    if (lo == line.size())
                        lo = j;
                    hi = j;
                }
            if (hi <= lo + 2)
                continue;
            std::vector<V> disp(line.size());
            for (size_t j = lo; j <= hi && j < line.size(); ++j)
                disp[j] = line[j] - project(path.points[j]);
            for (int pass = 0; pass < 2; ++pass)
                for (size_t j = lo + 1; j < hi && j + 1 < line.size(); ++j)
                    line[j] = project(path.points[j]) + (disp[j] * .5 + (disp[j - 1] + disp[j + 1]) * .25);
        }
    }
    std::stable_sort(out.order.begin(), out.order.end(),
                     [&](int a, int b) { return out.shapes[a].order < out.shapes[b].order; });
    return out;
}
using Index = std::map<std::string, int>;
inline int lookup(const Index &ids, const std::string &name) {
    auto j = ids.find(name);
    require(j != ids.end(), "unknown mesh reference " + name);
    return j->second;
}
inline std::string idOf(const J &p) {
    auto s = p.at("id").str();
    require(!s.empty() && s.size() <= 128 &&
                s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") ==
                    std::string::npos,
            "invalid mesh ID " + s);
    return s;
}
inline double bounded(const J &j, double lo, double hi) {
    double x = j.real();
    require(x >= lo && x <= hi, "mesh value outside limits");
    return x;
}
inline uint32_t color(const J &j) {
    return uint32_t(j.integer(0, UINT32_MAX));
}
inline Paint paint(const J &j) {
    Paint p;
    p.kind = int(j.at("kind").integer(0, 2));
    p.start = point(j.at("start"));
    p.end = point(j.at("end"));
    p.focus = point(j.at("focus"));
    p.width = bounded(j.at("width"), 0, 100000);
    for (auto &v : j.at("stops").list(1, 256)) {
        auto &a = v.list(2, 2);
        double pos = bounded(a[0], 0, 1);
        require(p.stops.empty() || pos >= p.stops.back().at, "unordered gradient stops");
        p.stops.push_back({pos, color(a[1])});
    }
    return p;
}
inline Index readBones(Model &m, const J::Array &bones) {
    std::map<std::string, const J *> byId;
    Index ids;
    std::set<std::string> visiting;
    for (auto &j : bones)
        require(byId.emplace(idOf(j), &j).second, "duplicate bone");
    std::function<int(const std::string &)> visit = [&](const std::string &id) -> int {
        if (ids.count(id))
            return ids.at(id);
        require(byId.count(id) && visiting.insert(id).second, "invalid bone hierarchy");
        auto &j = *byId.at(id);
        Bone b;
        if (!j.text("parent").empty())
            b.parent = visit(j.text("parent"));
        b.local = {point(j.at("position")), j.at("rotation").real() * rad};
        b.length = j.get("length").null() ? 0 : bounded(j.at("length"), 0, 100000);
        b.rest = b.parent < 0 ? b.local : m.bones[b.parent].rest.child(b.local);
        if (!j.get("physics").null()) {
            auto &ph = j.at("physics");
            b.active = !ph.boolean("anchored");
            b.stiffness = bounded(ph.at("stiffness"), 0, 10000);
            b.damping = bounded(ph.at("damping"), 0, 200);
            b.limit = bounded(ph.at("maxAngle"), 0, 360);
            b.drive = ph.at("drive").real();
        }
        uint32_t hash = 2166136261u;
        for (unsigned char c : id)
            hash = (hash ^ c) * 16777619u;
        b.phase = (hash % 6283) / 1000.;
        b.tail = id.rfind("tail", 0) == 0;
        int i = int(m.bones.size());
        ids[id] = i;
        m.bones.push_back(b);
        return i;
    };
    for (auto &j : bones)
        visit(idOf(j));
    // Spread the chain's phases in declaration order so the bend travels from root to tip
    // instead of every joint wobbling on its own hash.
    int joint = 0;
    for (auto &b : m.bones)
        if (b.tail)
            b.phase = double(joint++) * .6;
    // Active non-tail physics bones are the apple-leaf chain. Give them the same root-to-tip
    // progression; hashed phases made the four segments wobble independently and read as
    // noise instead of one continuous bend.
    int leafJoint = 0;
    for (auto &b : m.bones)
        if (b.active && !b.tail)
            b.phase = double(leafJoint++) * .6;
    return ids;
}
inline void readClips(Model &m, const J::Array &clips, const Index &ids) {
    std::vector<int> depth(clips.size()), cost(clips.size());
    m.clips.resize(clips.size());
    for (size_t i = 0; i < clips.size(); ++i) {
        auto &j = clips[i];
        auto &c = m.clips[i];
        c.op = int(j.at("op").integer(0, 7));
        if (c.op == 2) {
            c.mask = lookup(ids, j.at("mask").str());
            require(m.parts[c.mask].role == 6, "clip must reference mask");
        }
        if (c.op >= 3) {
            c.left = int(j.at("left").integer(0, int(clips.size()) - 1));
            c.right = int(j.at("right").integer(0, int(clips.size()) - 1));
        }
    }
    std::function<int(int, int)> visit = [&](int i, int level) {
        require(level <= 16 && depth[i] >= 0, "cyclic or deep clip");
        if (depth[i])
            return depth[i];
        depth[i] = -1;
        auto &c = m.clips[i];
        int d = 1;
        cost[i] = 1;
        if (c.op >= 3) {
            d += std::max(visit(c.left, level + 1), visit(c.right, level + 1));
            cost[i] += cost[c.left] + cost[c.right];
            c.simple = c.op == 3 && m.clips[c.left].simple && m.clips[c.right].simple;
        }
        require(d <= 16 && cost[i] <= 1024, "clip complexity limit");
        return depth[i] = d;
    };
    for (size_t i = 0; i < clips.size(); ++i)
        visit(int(i), 1);
}

inline void readGeometry(Part &p, const J &j, const Index &bones, const std::vector<Bone> &boneList, int clips,
                         int64_t &work) {
    p.visible = j.boolean("visible", true);
    p.binding = int(j.at("binding").integer(0, 5));
    auto &s = j.at("style");
    p.fill = s.boolean("hasFill");
    p.stroke = s.boolean("hasStroke");
    p.ink = color(s.at("fill"));
    p.outline = color(s.at("stroke"));
    p.width = bounded(s.at("width"), 0, 1000);
    p.alpha = bounded(s.at("alpha"), 0, 1);
    p.winding = j.boolean("winding");
    p.captured = j.boolean("captured");
    for (int i = 0; i < 9; ++i) {
        p.basis[i] = int(j.at("viewBasis").list(9, 9)[i].integer(0, 8));
        p.clips[i] = int(j.at("clipSamples").list(9, 9)[i].integer(-1, clips - 1));
        if (p.captured)
            p.paints[i] = paint(j.at("paintSamples").list(9, 9)[i]);
        p.angles.push_back(grid(i));
        p.keys.emplace_back();
    }
    std::vector<V> rest;
    std::vector<Tri> triangles;
    for (auto &v : j.at("nodes").list(3, 4096)) {
        auto &n = p.nodes.emplace_back();
        rest.push_back(n.rest = point(v.at("rest")));
        n.setup = point(v.at("setup"));
        for (int i = 0; i < 9; ++i)
            n.pose[i] = point(v.at("pose").list(9, 9)[i]);
    }
    for (auto &v : j.at("triangles").list(1, 16384)) {
        Tri t{};
        for (int i = 0; i < 3; ++i)
            t[i] = int(v.list(3, 3)[i].integer(0, int(rest.size()) - 1));
        require(std::abs(cross(rest[t[1]] - rest[t[0]], rest[t[2]] - rest[t[0]])) >= 1e-9, "degenerate triangle");
        triangles.push_back(t);
    }
    for (auto &v : j.at("paths").list(1, 8192)) {
        auto &path = p.paths.emplace_back();
        path.closed = v.boolean("closed");
        for (auto &q : v.at("points").list(path.closed ? 3 : 2, 65536)) {
            work -= triangles.size();
            require(work >= 0, "mesh binding budget exceeded");
            path.points.push_back(point(q));
            path.bindings.push_back(locate(rest, triangles, path.points.back()));
        }
    }
    auto &weights = j.at("boneWeights").list();
    require(weights.empty() || weights.size() == rest.size(), "bad skin weights");
    for (size_t i = 0; i < weights.size(); ++i) {
        double total = 0;
        for (auto &w : weights[i].list(0, 16)) {
            double weight = bounded(w.at("weight"), 0, 1);
            total += weight;
            p.nodes[i].weights.emplace_back(lookup(bones, w.at("bone").str()), weight);
        }
        require(p.nodes[i].weights.empty() || std::abs(total - 1) < .0002, "bad weight sum");
    }
    // The outline runs out along one side of the tail and back along the other, but the
    // control nodes only sit on the outer side. Everything from the tail root to the
    // shoulder therefore shares one coarse strip, and the barycentric binding hands the
    // back of the body a share of every swing. Points on the tail ride the bone chain
    // directly instead, so the body stays put.
    std::vector<int> tailBones;
    bool carriesTail = false;
    for (size_t k = 0; k < boneList.size(); ++k)
        if (boneList[k].tail)
            tailBones.push_back(int(k));
    for (auto &n : p.nodes)
        for (auto [k, w] : n.weights)
            carriesTail |= boneList[k].tail;
    if (carriesTail && tailBones.size() >= 2 && !p.paths.empty()) {
        auto &path = p.paths[0];
        std::vector<double> start(tailBones.size()), length(tailBones.size());
        double span = 0;
        for (size_t i = 0; i < tailBones.size(); ++i) {
            start[i] = span;
            length[i] = boneList[tailBones[i]].length;
            span += length[i];
        }
        // The nodes that carry the tail are drawn along the middle of it, so they make a
        // better ruler than the straight bone segments do.
        std::vector<V> chain;
        for (auto &n : p.nodes) {
            bool on = false;
            for (auto [k, w] : n.weights)
                on |= boneList[k].tail;
            if (on)
                chain.push_back(n.rest);
        }
        auto nearest = [&](V q, double &u) {
            double best = INFINITY, along = 0, walked = 0;
            for (size_t i = 0; i + 1 < chain.size(); ++i) {
                const V head = chain[i], arm = chain[i + 1] - head;
                const double len2 = arm.x * arm.x + arm.y * arm.y;
                const double len = std::sqrt(len2);
                const double t = len2 > 0 ? std::clamp(((q.x - head.x) * arm.x + (q.y - head.y) * arm.y) / len2, 0., 1.)
                                          : 0.;
                const double d = (q - (head + arm * t)).norm();
                if (d < best) {
                    best = d;
                    along = walked + t * len;
                }
                walked += len;
            }
            u = walked > 0 ? along / walked * span : 0;
            return best;
        };
        std::vector<double> gap;
        for (auto &q : path.points) {
            double u = 0;
            gap.push_back(nearest(q, u));
        }
        // The tail leaves the outline at its root, wanders off and comes back. Walk the
        // stretch that sits on the chain, then follow the far side down to the point
        // where it rejoins the body.
        size_t first = 0;
        while (first + 1 < gap.size() && gap[first] >= 2.)
            ++first;
        size_t ride = first;
        while (ride + 1 < gap.size() && gap[ride + 1] < 2.)
            ++ride;
        size_t stop = ride;
        if (ride + 1 < gap.size()) {
            size_t peak = gap.size();
            for (size_t i = ride; i + 1 < gap.size(); ++i)
                if (gap[i] >= 2. && gap[i] >= gap[i + 1]) {
                    peak = i;
                    break;
                }
            for (size_t i = peak + 1; i + 1 < gap.size() && peak < gap.size(); ++i)
                if (gap[i] <= gap[i - 1] && gap[i] < gap[i + 1]) {
                    stop = i;
                    break;
                }
        }
        path.skinned = true;
        path.skin.assign(path.points.size(), {});
        // Weights have to overlap generously: three straight bones cannot trace an arc, so a
        // narrow falloff leaves most points on a single bone and the outline bends in facets
        // at the joints. A wide smoothstep window keeps every tail point blended from two or
        // three bones, which is what makes the curve read as one continuous bend.
        const double blend = std::max(6., span * .34), root = span * .22;
        // Measure along the outline instead of dropping every point onto the chain. The
        // tail comes back on its far side, where a plain projection snaps between joints
        // and would crease the outline; the outline's own arc length stays continuous.
        std::vector<double> arc(path.points.size(), 0);
        for (size_t i = first + 1; i < path.points.size(); ++i)
            arc[i] = arc[i - 1] + (path.points[i] - path.points[i - 1]).norm();
        size_t tip = first;
        double tipU = 0;
        for (size_t i = first; i <= stop && i < path.points.size(); ++i) {
            double u = 0;
            nearest(path.points[i], u);
            if (u > tipU) {
                tipU = u;
                tip = i;
            }
        }
        const double back = std::max(1e-6, arc[tip] - arc[first]), forth = std::max(1e-6, arc[stop] - arc[tip]);
        for (size_t j = first; j <= stop && j < path.points.size(); ++j) {
            const double u = j <= tip ? tipU * (arc[j] - arc[first]) / back : tipU * (1 - (arc[j] - arc[tip]) / forth);
            // The first stretch of the tail stays welded to the body so the root does not
            // tear away from the hips.
            const double grip = smooth(u / root);
            if (grip <= 0)
                continue;
            std::vector<std::pair<int, double>> bones_;
            double sum = 0;
            for (size_t i = 0; i < tailBones.size(); ++i) {
                const double half = length[i] * .5, d = std::abs(u - (start[i] + half)) - half;
                // Smoothstep instead of a linear ramp: a linear falloff has a kink in its
                // slope where the window closes, and that kink shows up as a crease.
                const double w = d <= 0 ? 1. : smooth(1 - d / blend);
                if (w <= 0)
                    continue;
                bones_.push_back({tailBones[i], w});
                sum += w;
            }
            if (sum <= 0)
                continue;
            for (auto &e : bones_)
                e.second = e.second / sum * grip;
            path.skin[j] = bones_;
        }
    }
    bool interpolate = false;
    for (auto &v : j.at("angleKeys").list(0, 128)) {
        V a = point(v.at("angle"));
        require(std::abs(a.x) <= 1 && std::abs(a.y) <= 1, "angle out of range");
        size_t i = 0;
        while (i < p.angles.size() && (p.angles[i] - a).norm() >= .0001)
            ++i;
        if (i == p.angles.size()) {
            p.angles.push_back(a);
            p.keys.emplace_back();
        }
        auto &k = p.keys[i];
        require(!k.set, "duplicate angle");
        k.set = true;
        k.hasOrder = v.boolean("hasOrder");
        k.hasVisible = v.boolean("hasVisible");
        k.visible = v.boolean("visible");
        k.hasProjection = v.boolean("hasProjection");
        if (k.hasOrder)
            k.order = int(v.at("order").integer(-10000, 10000));
        if (k.hasProjection)
            k.projection = point(v.at("projection"));
        for (auto &q : v.at("offsets").list())
            k.offsets.push_back(point(q));
        require(k.offsets.empty() || k.offsets.size() == rest.size(), "bad angle offsets");
        interpolate |= k.hasProjection || !k.offsets.empty();
    }
    if (interpolate)
        p.faces = triangulate(p.angles);
}
inline void split(Model &m, const Index &ids, Split mode) {
    int preview = ids.count("preview_cat") ? ids.at("preview_cat") : -1;
    auto within = [&](int i, const char *name) {
        if (!ids.count(name))
            return false;
        int target = ids.at(name);
        while (i >= 0) {
            if (i == target)
                return true;
            i = m.parts[i].parent;
        }
        return false;
    };
    // A group stored after its painted descendants is a tree record. Split just
    // above the preview's last path so interleaved backings stay behind the face.
    for (int i = preview - 1; i >= 0; --i)
        if (!m.parts[i].paths.empty() && within(i, "preview_cat")) {
            preview = i + 1;
            break;
        }
    for (int i = 0; i < int(m.parts.size()); ++i) {
        auto &p = m.parts[i];
        p.groupBack = within(i, "accessory_back");
        p.arm = within(i, "arm_left") || within(i, "arm_right");
        p.preview = within(i, "preview_cat");
        bool back = mode == Split::back || (mode == Split::automatic && i < preview) ||
                    (mode == Split::groups && within(i, "accessory_back"));
        p.pass = p.preview ? Pass::hidden : back ? Pass::behind : Pass::front;
    }
}
inline void measure(Model &m) {
    // Each rotation moves a point by at most the chord swept around its joint.
    // Sum the child and ancestor displacements before expanding the nine-view envelope.
    for (int i = 0; i < 9; ++i) {
        auto f = evaluate(m, grid(i));
        for (int index : f.order) {
            auto &p = m.parts[index];
            double pad = p.width;
            for (auto &n : p.nodes)
                for (auto [b, w] : n.weights)
                    if (w > 0) {
                        double movement = 0;
                        for (int k = b; k >= 0; k = m.bones[k].parent) {
                            auto &bone = m.bones[k];
                            if (bone.active)
                                movement +=
                                    2 * (n.rest + n.setup - bone.rest.origin).norm() *
                                    std::sin(std::min(180., bone.limit > 0 ? bone.limit * 1.15 : 180.) * rad * .5);
                        }
                        pad = std::max(pad, movement + p.width);
                    }
            for (auto &line : f.shapes[index].lines)
                for (auto q : line)
                    character::include(m.bounds, {float(q.x), float(q.y)}, float(pad));
        }
    }
}
// The cat is drawn from its left turn. A hand-traced right turn never quite mirrors it: the
// far cheek comes out a few pixels narrow, the far ear sits a little too far in, and matching
// the two sides by eye is hopeless. Rebuild every +x view sample from the -x one, through the
// node each point mirrors onto, so turning right *is* turning left flipped about the face
// line. The twin is whichever shape covers the mirrored outline: the part itself for the head
// and the masks, the other ear or the other eye for shapes that only exist on one side.
// Anything without a twin - the body, with its tail on one side - is left alone, and it
// carries no view offsets of its own.
inline void mirrorTurns(Model &m, double axis = 191) {
    // For each node of `from`, the node of `to` it lands on once the face is flipped, and how
    // far off the closest one is. Real twins stay under a pixel apart.
    auto mapTo = [&](const Part &from, const Part &to) {
        const size_t n = from.nodes.size();
        std::vector<int> map(n, 0);
        double worst = 0;
        for (size_t i = 0; i < n; ++i) {
            const V want{2 * axis - from.nodes[i].rest.x, from.nodes[i].rest.y};
            double best = INFINITY;
            for (size_t j = 0; j < to.nodes.size(); ++j)
                if (const double d = (to.nodes[j].rest - want).norm(); d < best) {
                    best = d;
                    map[i] = int(j);
                }
            worst = std::max(worst, best);
        }
        // A closed outline lists its nodes in order, so its mirror is the same list read
        // backwards from some offset. That pairing is one to one; nearest-neighbour matching
        // is not - two nodes can claim the same partner - and the repeats leave a couple of
        // pixels of wobble in an outline that should land square on its twin.
        if (to.nodes.size() != n || n < 4)
            return std::pair{map, worst};
        std::vector<int> reversed(n, 0);
        double best = INFINITY;
        for (size_t s = 0; s < n; ++s) {
            double error = 0;
            for (size_t j = 0; j < n && error < best; ++j) {
                const auto &at = to.nodes[(s + n - j) % n].rest;
                error = std::max(error, (from.nodes[j].rest - V{2 * axis - at.x, at.y}).norm());
            }
            if (error < best) {
                best = error;
                for (size_t j = 0; j < n; ++j)
                    reversed[j] = int((s + n - j) % n);
            }
        }
        // The one-to-one pairing wins whenever it fits at all, even when nearest-neighbour
        // comes out a hair closer: repeating a partner is what leaves the wobble.
        if (best <= 1.5)
            return std::pair{reversed, best};
        return std::pair{map, worst};
    };
    auto flipped = [](V v) { return V{-v.x, v.y}; };
    for (auto &p : m.parts) {
        const size_t n = p.nodes.size();
        if (n < 3)
            continue;
        // A part that never moves between views has nothing to mirror, and no twin worth
        // looking for either.
        bool moves = false;
        for (auto &node : p.nodes)
            for (int v : {0, 3, 6})
                moves |= node.pose[v].norm() > .5;
        if (!moves)
            continue;
        // Its own left views are the reference whenever the outline is symmetric, which is
        // what the head and the masks are. Only a shape that lives on one side of the face
        // borrows from the shape across the line.
        const auto [own, ownError] = mapTo(p, p);
        const Part *twin = &p;
        std::vector<int> onto = own;
        if (ownError > 1.5) {
            twin = nullptr;
            double worst = 1.5;
            for (auto &q : m.parts) {
                if (&q == &p || q.nodes.size() != n)
                    continue;
                auto [map, error] = mapTo(p, q);
                if (error < worst) {
                    worst = error;
                    twin = &q;
                    onto = std::move(map);
                }
            }
            if (!twin)
                continue;
        }
        auto mirrorOffsets = [&](const std::vector<V> &src, const std::vector<int> &map) {
            std::vector<V> out(src.size());
            for (size_t j = 0; j < src.size() && j < map.size(); ++j)
                out[j] = flipped(src[size_t(map[j])]);
            return out;
        };
        auto mirrorKey = [&](const Key &k, const std::vector<int> &map) {
            Key out = k;
            out.offsets = mirrorOffsets(k.offsets, map);
            out.projection = flipped(k.projection);
            return out;
        };
        // Node offsets: views 2, 5 and 8 are the right turns, 0, 3 and 6 their left twins.
        for (int v : {2, 5, 8})
            for (size_t j = 0; j < n; ++j)
                p.nodes[j].pose[v] = flipped(twin->nodes[size_t(onto[j])].pose[v - 2]);
        // Angle keys: a correction stored at a left angle has to exist at the mirrored right
        // angle too, or the right turn blends straight past it.
        auto seek = [](V a, const std::vector<V> &within) {
            for (size_t i = 0; i < within.size(); ++i)
                if ((within[i] - a).norm() < .0001)
                    return i;
            return size_t(-1);
        };
        std::vector<V> angles;
        std::vector<Key> keys;
        for (size_t i = 0; i < p.angles.size(); ++i) {
            const V a = p.angles[i];
            angles.push_back(a);
            const size_t source = a.x > .0001 ? seek({-a.x, a.y}, twin->angles) : size_t(-1);
            keys.push_back(source == size_t(-1) ? p.keys[i]
                                                : mirrorKey(twin->keys[source], twin == &p ? own : onto));
        }
        // A left correction with no right twin of its own gets one, mirrored off itself.
        for (size_t i = 0, end = angles.size(); i < end; ++i) {
            const V a = angles[i];
            if (a.x > -.0001 || seek({-a.x, a.y}, angles) != size_t(-1))
                continue;
            if (seek(a, twin->angles) == size_t(-1) && ownError > 1.5)
                continue;
            angles.push_back({-a.x, a.y});
            keys.push_back(mirrorKey(p.keys[i], own));
        }
        p.angles = angles;
        p.keys = keys;
        if (!p.faces.empty())
            p.faces = triangulate(p.angles);
    }
    m.bounds = character::Bounds{};
    measure(m);
}
inline Model parse(std::string_view text, Split mode = Split::body) {
    require(text.size() <= 8 * 1024 * 1024, "mesh exceeds 8 MiB");
    auto root = json_min::parse(text);
    require(root.text("format") == "CatKitchenMesh" && root.at("version").integer() == 5,
            "expected CatKitchenMesh v5");
    Model m;
    auto bones = readBones(m, root.at("bones").list(0, 64));
    auto &parts = root.at("parts").list(1, 256);
    Index ids;
    m.parts.resize(parts.size());
    m.names.resize(parts.size());
    for (size_t i = 0; i < parts.size(); ++i) {
        require(ids.emplace(idOf(parts[i]), int(i)).second, "duplicate mesh ID");
        m.names[i] = idOf(parts[i]);
        auto &p = m.parts[i];
        p.role = int(parts[i].at("role").integer(0, 6));
        p.order = p.role <= 2 ? p.role * 10 : 100 + int(i) * 10;
    }
    readClips(m, root.at("asset").at("clips").list(0, 256), ids);
    int64_t work = 120000000;
    for (size_t i = 0; i < parts.size(); ++i) {
        auto &p = m.parts[i];
        auto &j = parts[i];
        if (!j.text("parent").empty()) {
            p.parent = lookup(ids, j.text("parent"));
            require(m.parts[p.parent].role == 5, "expected group parent");
        }
        readGeometry(p, j, bones, m.bones, int(m.clips.size()), work);
    }
    for (auto &p : m.parts) {
        size_t count = 0;
        for (int i = p.parent; i >= 0; i = m.parts[i].parent)
            require(++count < m.parts.size(), "cyclic mesh group");
    }
    // An eye group stacks rim, iris and pupil. Order the drawn shapes by area so the
    // runtime knows which layer each one is: the innermost slides furthest, the next one
    // follows by the room the rim leaves, and the rim only closes.
    for (size_t g = 0; g < parts.size(); ++g) {
        const auto& name = m.names[g];
        const bool animatedEye = name.rfind("eye", 0) == 0;
        if (m.parts[g].role != 5 || (!animatedEye && name.rfind("effort_eye_", 0) != 0))
            continue;
        std::vector<std::pair<double, int>> drawn;
        for (size_t i = 0; i < parts.size(); ++i) {
            auto &p = m.parts[i];
            if (p.parent != int(g) || p.role == 5 || p.role == 6)
                continue;
            double l = 1e9, t = 1e9, r = -1e9, b = -1e9;
            for (auto &path : p.paths)
                for (auto &v : path.points) {
                    l = std::min(l, v.x);
                    t = std::min(t, v.y);
                    r = std::max(r, v.x);
                    b = std::max(b, v.y);
                }
            if (l > r)
                continue;
            drawn.emplace_back((r - l) * (b - t), int(i));
        }
        if (drawn.empty())
            continue;
        std::sort(drawn.begin(), drawn.end());
        for (const auto& part : drawn)
            m.parts[part.second].effortEye = true;
        m.parts[drawn.back().second].effortMark = true;
        if (!animatedEye || drawn.size() < 2)
            continue;
        m.parts[drawn.front().second].pupil = true;
        for (size_t k = 0; k < drawn.size() && k < 3; ++k)
            m.parts[drawn[k].second].eyeRole = int(k) + 1;
    }
    split(m, ids, mode);
    measure(m);
    return m;
}
} // namespace catmesh
