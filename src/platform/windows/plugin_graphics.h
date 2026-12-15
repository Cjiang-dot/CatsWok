#pragma once
namespace art {
inline void gradient(Graphics &g, const RadialGradientBrush &b, bool radial, const RectF *domain = nullptr) {
    RectF clip;
    g.GetVisibleClipBounds(&clip);
    // The stops are a fraction of the gradient's own box, never of whatever happens to be
    // visible. Reading the visible clip here made a soft coat repaint itself whenever a
    // nearby outline moved. The brush coordinates stay anchored to the part.
    const RectF span = domain ? *domain : clip;
    std::vector<Color> colors = b.colors;
    std::vector<float> stops = b.stops;
    if (stops.front() > 0) {
        stops.insert(stops.begin(), 0);
        colors.insert(colors.begin(), colors.front());
    }
    if (stops.back() < 1) {
        stops.push_back(1);
        colors.push_back(colors.back());
    }
    if (radial) {
        SolidBrush edge(colors.back());
        g.FillRectangle(&edge, clip);
        GraphicsPath circle;
        circle.AddEllipse(-1.f, -1.f, 2.f, 2.f);
        PathGradientBrush brush(&circle);
        brush.SetCenterPoint(b.from);
        brush.SetFocusScales(b.radius, b.radius);
        std::reverse(colors.begin(), colors.end());
        std::reverse(stops.begin(), stops.end());
        for (auto &t : stops)
            t = 1 - t;
        brush.SetInterpolationColors(colors.data(), stops.data(), int(colors.size()));
        g.FillPath(&brush, &circle);
    } else {
        float dx = b.to.X - b.from.X, dy = b.to.Y - b.from.Y, d = dx * dx + dy * dy;
        if (d < 1e-12f)
            return;
        float lo = 0, hi = 1;
        const auto cover = [&](const RectF &bounds, float pad) {
            for (float x : {bounds.X, bounds.X + bounds.Width})
                for (float y : {bounds.Y, bounds.Y + bounds.Height}) {
                    const float t = ((x - b.from.X) * dx + (y - b.from.Y) * dy) / d;
                    lo = std::min(lo, t - pad);
                    hi = std::max(hi, t + pad);
                }
        };
        cover(span, 0.f);
        // Warped paths may extend past their paint box. Extend the endpoint colors
        // through the visible clip so GDI+ never tiles the opposite end into it.
        cover(clip, 1.f / std::sqrt(d));
        if (hi - lo < 1e-6f)
            return;
        auto at = [&](float t) { return PointF(b.from.X + t * dx, b.from.Y + t * dy); };
        for (auto &t : stops)
            t = (t - lo) / (hi - lo);
        if (lo < 0) {
            stops.insert(stops.begin(), 0);
            colors.insert(colors.begin(), colors.front());
        }
        if (hi > 1) {
            stops.push_back(1);
            colors.push_back(colors.back());
        }
        LinearGradientBrush brush(at(lo), at(hi), colors.front(), colors.back());
        brush.SetInterpolationColors(colors.data(), stops.data(), int(colors.size()));
        g.FillRectangle(&brush, clip);
    }
}
inline void drawPng(Graphics &g, const std::shared_ptr<const std::string> &data, RectF box, BYTE alpha) {
    struct Entry {
        std::weak_ptr<const std::string> bytes;
        std::shared_ptr<IStream> stream;
        std::unique_ptr<Bitmap> bitmap;
    };
    thread_local std::map<const void *, Entry> cache;
    auto &e = cache[data.get()];
    if (e.bytes.expired()) {
        IStream *raw = nullptr;
        if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &raw)))
            return;
        e.bitmap.reset();
        e.stream.reset(raw, [](IStream *s) { s->Release(); });
        if (FAILED(raw->Write(data->data(), ULONG(data->size()), nullptr)) ||
            FAILED(raw->Seek({}, STREAM_SEEK_SET, nullptr)))
            return;
        e.bitmap = std::make_unique<Bitmap>(raw);
        e.bytes = data;
        for (auto i = cache.begin(); i != cache.end();)
            if (i->second.bytes.expired())
                i = cache.erase(i);
            else
                ++i;
    }
    auto *bitmap = e.bitmap.get();
    if (!bitmap || !bitmap->GetWidth())
        return;
    ColorMatrix matrix{};
    for (int i = 0; i < 5; ++i)
        matrix.m[i][i] = 1;
    matrix.m[3][3] = alpha / 255.f;
    ImageAttributes attrs;
    attrs.SetColorMatrix(&matrix);
    g.DrawImage(bitmap, box, 0.f, 0.f, float(bitmap->GetWidth()), float(bitmap->GetHeight()), UnitPixel, &attrs);
}
template <class Draw>
void compoundClip(Graphics &g, const catmesh::Model &m, const MeshPaths &paths, int clip, RectF, Draw draw) {
    std::function<std::unique_ptr<Region>(int)> mask = [&](int i) {
        auto &c = m.clips[i];
        auto a = std::make_unique<Region>();
        if (c.op == 1)
            a->MakeEmpty();
        if (c.op == 2)
            a->Intersect(paths[c.mask].get());
        if (c.op >= 3) {
            a = mask(c.left);
            auto b = mask(c.right);
            switch (c.op) {
            case 3:
                a->Intersect(b.get());
                break;
            case 4:
                a->Union(b.get());
                break;
            case 5:
                a->Xor(b.get());
                break;
            case 6:
                a->Exclude(b.get());
                break;
            case 7:
                a->Complement(b.get());
                break;
            }
        }
        return a;
    };
    auto region = mask(clip);
    g.SetClip(region.get(), CombineModeIntersect);
    draw();
}
} // namespace art
