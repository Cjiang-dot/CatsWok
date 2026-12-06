#pragma once
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <array>
#include <cstdint>

namespace windraw {

inline bool needsSoftwareCoverage() {
    // Some GDI+ implementations accept SmoothingModeAntiAlias but still rasterize
    // path fills with binary coverage. Probe the pixels once after GDI+ startup.
    static const bool hasCoverage = [] {
        constexpr int side = 8;
        std::array<BYTE, side * side * 4> pixels{};
        {
            Gdiplus::Bitmap bitmap(side, side, side * 4, PixelFormat32bppPARGB, pixels.data());
            Gdiplus::Graphics graphics(&bitmap);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            Gdiplus::GraphicsPath path;
            path.AddEllipse(1.15f, 1.35f, 5.7f, 5.1f);
            Gdiplus::SolidBrush brush(Gdiplus::Color(255, 255, 255, 255));
            graphics.FillPath(&brush, &path);
            graphics.Flush(Gdiplus::FlushIntentionSync);
        }
        for (std::size_t i = 3; i < pixels.size(); i += 4)
            if (pixels[i] != 0 && pixels[i] != 255) return true;
        return false;
    }();
    return !hasCoverage;
}

// Average coverage and color in premultiplied space so transparent samples
// cannot darken the straight color when the frame is later sent to a browser.
inline void resolveCoverage2x(const std::uint8_t* samples, std::uint8_t* pixels, int width, int height) {
    const auto stride = std::size_t(width) * 8;
    for (int y = 0; y < height; ++y) {
        const auto* top = samples + std::size_t(y) * 2 * stride;
        const auto* bottom = top + stride;
        for (int x = 0; x < width; ++x, top += 8, bottom += 8, pixels += 4) {
            for (int channel = 0; channel < 4; ++channel) {
                const unsigned sum = top[channel] + top[channel + 4] + bottom[channel] + bottom[channel + 4];
                pixels[channel] = static_cast<std::uint8_t>((sum + 2) / 4);
            }
        }
    }
}

} // namespace windraw
