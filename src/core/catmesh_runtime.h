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
    bool active = false;
    double stiffness = 0, damping = 0, limit = 0, drive = 0, phase = 0;
};
struct Spring {
    double angle = 0, speed = 0;
};
struct Motion {
    std::vector<Spring> states;
    V last;
    bool started = false;
    void step(const std::vector<Bone> &bones, V angle, double dt, double time, V acceleration = {},
              bool jumped = false) {
        if (states.size() != bones.size()) {
            states.assign(bones.size(), {});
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
                double target = drive * b.drive * 16 + std::sin(time * .9 + b.phase * .5) * 2.4 +
                                std::sin(time * 2.3 + b.phase) * std::min(1., velocity.norm() / 1.5) * 1.6;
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
         stroke = false;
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
    character::Bounds bounds;
};
struct Shape {
    int part = 0, order = 0, clip = -1;
    bool visible = false;
    std::vector<std::vector<V>> lines;
};
struct Frame {
    Cell cell;
    std::vector<Shape> shapes;
    std::vector<int> order;
};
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
inline V baseProjection(const Part &p, V angle, V point) {
    std::array<V, 9> changes{};
    for (int j = 0; j < 9; ++j)
        if (j != p.basis[j])
            changes[j] = surface(p.binding, grid(p.basis[j]), point) - surface(p.binding, grid(j), point);
    return surface(p.binding, angle, point) + Cell(angle).curved(changes);
}
inline Frame evaluate(const Model &m, V angle, const Motion &motion = {}, bool hideArms = false) {
    angle = {std::clamp(angle.x, -1., 1.), std::clamp(angle.y, -1., 1.)};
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
            V q = baseProjection(p, angle, v);
            for (int j = 0; j < 3; ++j) {
                int k = keys.ids[j];
                auto &key = p.keys[k];
                if (keys.weights[j] > 0 && key.hasProjection)
                    q = q + (baseProjection(p, key.projection, v) - baseProjection(p, p.angles[k], v)) *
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
            V q = project(total > 0 ? bent * (1 / total) : v) + out.cell.curved(n.pose);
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
            for (size_t j = 0; j < path.points.size(); ++j)
                line.push_back(project(path.points[j]) + path.bindings[j].apply(offsets));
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
        int i = int(m.bones.size());
        ids[id] = i;
        m.bones.push_back(b);
        return i;
    };
    for (auto &j : bones)
        visit(idOf(j));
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

inline void readGeometry(Part &p, const J &j, const Index &bones, int clips, int64_t &work) {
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
    for (size_t i = 0; i < parts.size(); ++i) {
        require(ids.emplace(idOf(parts[i]), int(i)).second, "duplicate mesh ID");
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
        readGeometry(p, j, bones, int(m.clips.size()), work);
    }
    for (auto &p : m.parts) {
        size_t count = 0;
        for (int i = p.parent; i >= 0; i = m.parts[i].parent)
            require(++count < m.parts.size(), "cyclic mesh group");
    }
    split(m, ids, mode);
    measure(m);
    return m;
}
} // namespace catmesh
