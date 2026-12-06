#pragma once
#include <ImageIO/ImageIO.h>
namespace art {
inline void gradient(Graphics &g, const RadialGradientBrush &b, bool radial) {
    std::vector<CGFloat> colors, stops(b.stops.begin(), b.stops.end());
    for (auto c : b.colors)
        colors.insert(colors.end(), {c.r, c.g, c.b, c.a});
    auto space = CGColorSpaceCreateDeviceRGB();
    auto gradient = CGGradientCreateWithColorComponents(space, colors.data(), stops.data(), stops.size());
    CGColorSpaceRelease(space);
    if (!gradient)
        return;
    auto flags = kCGGradientDrawsBeforeStartLocation | kCGGradientDrawsAfterEndLocation;
    if (radial)
        CGContextDrawRadialGradient(g.ctx, gradient, b.from, b.radius, b.to, 1, flags);
    else
        CGContextDrawLinearGradient(g.ctx, gradient, b.from, b.to, flags);
    CGGradientRelease(gradient);
}
inline void drawPng(Graphics &g, const std::shared_ptr<const std::string> &data, RectF box, BYTE alpha) {
    struct Decoded {
        std::weak_ptr<const std::string> bytes;
        CGImageRef image = nullptr;
        ~Decoded() {
            if (image)
                CGImageRelease(image);
        }
    };
    thread_local std::map<const void *, Decoded> cache;
    auto &entry = cache[data.get()];
    if (entry.bytes.expired()) {
        if (entry.image)
            CGImageRelease(entry.image);
        auto bytes = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(data->data()), data->size());
        auto src = CGImageSourceCreateWithData(bytes, nullptr);
        CFRelease(bytes);
        entry.image = src ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
        if (src)
            CFRelease(src);
        entry.bytes = data;
        for (auto i = cache.begin(); i != cache.end();)
            if (i->second.bytes.expired())
                i = cache.erase(i);
            else
                ++i;
    }
    if (!entry.image)
        return;
    ScopedGraphicsState state(g);
    CGContextSetAlpha(g.ctx, alpha / 255.);
    g.TranslateTransform(box.X, box.Y + box.Height);
    g.ScaleTransform(1, -1);
    CGContextDrawImage(g.ctx, CGRectMake(0, 0, box.Width, box.Height), entry.image);
}
// Rasterize only the part's clipped bounds. Keep one grayscale context and
// one byte plane per active expression depth across consecutive frames.
struct MaskSurface {
    CGContextRef context = nullptr;
    size_t width = 0, height = 0;
    std::array<std::vector<unsigned char>, 17> planes;
    ~MaskSurface() {
        if (context)
            CGContextRelease(context);
    }
    bool resize(size_t w, size_t h) {
        if (context && width >= w && height >= h && width * height <= 4 * w * h)
            return true;
        if (context)
            CGContextRelease(context);
        width = (w + 31) & ~size_t(31);
        height = (h + 31) & ~size_t(31);
        auto gray = CGColorSpaceCreateDeviceGray();
        context = CGBitmapContextCreate(nullptr, width, height, 8, width, gray, kCGImageAlphaNone);
        CGColorSpaceRelease(gray);
        return context;
    }
};
template <class Draw>
void compoundClip(Graphics &g, const catmesh::Model &m, const MeshPaths &paths, int clip, RectF box, Draw draw) {
    CGRect rect = CGRectIntersection(CGContextGetClipBoundingBox(g.ctx), CGRectInset(CGRect(box), -4, -4));
    if (CGRectIsEmpty(rect) || CGRectIsInfinite(rect))
        return;
    auto t = CGContextGetCTM(g.ctx);
    double scale =
        std::max(.01, std::min({std::hypot(t.a, t.b), 2048. / rect.size.width, 2048. / rect.size.height}));
    thread_local MaskSurface s;
    if (!s.resize(size_t(std::ceil(rect.size.width * scale)), size_t(std::ceil(rect.size.height * scale))))
        return;
    size_t n = s.width * s.height;
    auto ctx = s.context;
    std::function<void(int, int)> mask = [&](int i, int level) {
        auto &c = m.clips[i];
        auto &a = s.planes[level];
        a.resize(n);
        if (c.op < 2) {
            std::fill(a.begin(), a.end(), c.op ? 0 : 255);
            return;
        }
        if (c.op == 2) {
            CGContextSaveGState(ctx);
            CGContextSetGrayFillColor(ctx, 0, 1);
            CGContextFillRect(ctx, CGRectMake(0, 0, s.width, s.height));
            CGContextScaleCTM(ctx, scale, scale);
            CGContextTranslateCTM(ctx, -rect.origin.x, -rect.origin.y);
            CGContextSetGrayFillColor(ctx, 1, 1);
            CGContextAddPath(ctx, paths[c.mask]->path);
            if (paths[c.mask]->winding)
                CGContextFillPath(ctx);
            else
                CGContextEOFillPath(ctx);
            CGContextRestoreGState(ctx);
            CGContextFlush(ctx);
            std::memcpy(a.data(), CGBitmapContextGetData(ctx), n);
            return;
        }
        mask(c.left, level);
        mask(c.right, level + 1);
        auto &b = s.planes[level + 1];
        for (size_t j = 0; j < n; ++j) {
            unsigned x = a[j], y = b[j], xy = (x * y + 127) / 255;
            switch (c.op) {
            case 3:
                a[j] = xy;
                break;
            case 4:
                a[j] = x + y - xy;
                break;
            case 5:
                a[j] = x + y - 2 * xy;
                break;
            case 6:
                a[j] = x - xy;
                break;
            case 7:
                a[j] = y - xy;
                break;
            }
        }
    };
    mask(clip, 0);
    std::memcpy(CGBitmapContextGetData(ctx), s.planes[0].data(), n);
    auto image = CGBitmapContextCreateImage(ctx);
    if (!image)
        return;
    rect.size = {s.width / scale, s.height / scale};
    CGContextClipToMask(g.ctx, rect, image);
    CGImageRelease(image);
    draw();
}
} // namespace art
