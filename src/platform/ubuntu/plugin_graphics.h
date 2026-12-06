#pragma once
namespace art {
inline void gradient(Graphics &g, const RadialGradientBrush &b, bool radial) {
    auto p = radial ? cairo_pattern_create_radial(b.from.X, b.from.Y, b.radius, b.to.X, b.to.Y, 1)
                    : cairo_pattern_create_linear(b.from.X, b.from.Y, b.to.X, b.to.Y);
    for (size_t i = 0; i < b.colors.size(); ++i) {
        auto c = b.colors[i];
        cairo_pattern_add_color_stop_rgba(p, b.stops[i], c.r, c.g, c.b, c.a);
    }
    cairo_pattern_set_extend(p, CAIRO_EXTEND_PAD);
    cairo_set_source(g.cr, p);
    cairo_paint(g.cr);
    cairo_pattern_destroy(p);
}
inline void drawPng(Graphics &g, const std::shared_ptr<const std::string> &data, RectF box, BYTE alpha) {
    struct Entry {
        std::weak_ptr<const std::string> bytes;
        std::shared_ptr<cairo_surface_t> image;
    };
    thread_local std::map<const void *, Entry> cache;
    auto &e = cache[data.get()];
    if (e.bytes.expired()) {
        std::string_view bytes = *data;
        auto *image = cairo_image_surface_create_from_png_stream(
            [](void *ctx, unsigned char *out, unsigned n) {
                auto &s = *static_cast<std::string_view *>(ctx);
                if (n > s.size())
                    return CAIRO_STATUS_READ_ERROR;
                std::memcpy(out, s.data(), n);
                s.remove_prefix(n);
                return CAIRO_STATUS_SUCCESS;
            },
            &bytes);
        e = {data, {image, cairo_surface_destroy}};
        for (auto i = cache.begin(); i != cache.end();)
            if (i->second.bytes.expired())
                i = cache.erase(i);
            else
                ++i;
    }
    auto p = e.image.get();
    if (cairo_surface_status(p) != CAIRO_STATUS_SUCCESS)
        return;
    ScopedGraphicsState state(g);
    g.TranslateTransform(box.X, box.Y);
    g.ScaleTransform(box.Width / cairo_image_surface_get_width(p), box.Height / cairo_image_surface_get_height(p));
    cairo_set_source_surface(g.cr, p, 0, 0);
    cairo_paint_with_alpha(g.cr, alpha / 255.);
}
template <class Draw>
void compoundClip(Graphics &g, const catmesh::Model &m, const MeshPaths &paths, int clip, RectF box, Draw draw) {
    auto cr = g.cr;
    cairo_rectangle(cr, box.X - 4, box.Y - 4, box.Width + 8, box.Height + 8);
    cairo_clip(cr);
    std::function<cairo_pattern_t *(int)> mask = [&](int i) {
        auto &c = m.clips[i];
        cairo_push_group_with_content(cr, CAIRO_CONTENT_ALPHA);
        cairo_set_operator(cr, CAIRO_OPERATOR_OVER);
        cairo_set_source_rgba(cr, 1, 1, 1, 1);
        if (!c.op)
            cairo_paint(cr);
        else if (c.op == 2) {
            paths[c.mask]->append(cr);
            cairo_set_fill_rule(cr, paths[c.mask]->winding ? CAIRO_FILL_RULE_WINDING : CAIRO_FILL_RULE_EVEN_ODD);
            cairo_fill(cr);
        } else if (c.op >= 3) {
            auto a = mask(c.left), b = mask(c.right);
            cairo_set_source(cr, a);
            cairo_paint(cr);
            constexpr cairo_operator_t ops[] = {CAIRO_OPERATOR_DEST_IN, CAIRO_OPERATOR_OVER, CAIRO_OPERATOR_XOR,
                                                CAIRO_OPERATOR_DEST_OUT, CAIRO_OPERATOR_OUT};
            cairo_set_operator(cr, ops[c.op - 3]);
            cairo_set_source(cr, b);
            cairo_paint(cr);
            cairo_pattern_destroy(a);
            cairo_pattern_destroy(b);
        }
        return cairo_pop_group(cr);
    };
    auto alpha = mask(clip);
    cairo_push_group(cr);
    draw();
    cairo_pop_group_to_source(cr);
    cairo_mask(cr, alpha);
    cairo_pattern_destroy(alpha);
}
} // namespace art
