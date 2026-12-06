#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include "platform/windows/path_coverage.h"
#include <cassert>
#include <cstdio>

int main() {
    // Corresponding color and alpha must fall together at a transparent edge.
    constexpr std::array<BYTE, 16> redCorner{0,0,255,255, 0,0,0,0, 0,0,0,0, 0,0,0,0};
    std::array<BYTE, 4> edge{};
    windraw::resolveCoverage2x(redCorner.data(), edge.data(), 1, 1);
    const std::array<BYTE, 4> expected{0,0,64,64};
    assert(edge == expected);

    ULONG_PTR graphics = 0;
    Gdiplus::GdiplusStartupInput options;
    assert(Gdiplus::GdiplusStartup(&graphics, &options, nullptr) == Gdiplus::Ok);
    constexpr int side = 16;
    std::array<BYTE, 4 * side * side * 4> samples{};
    {
        Gdiplus::Bitmap bitmap(side * 2, side * 2, side * 8, PixelFormat32bppPARGB, samples.data());
        Gdiplus::Graphics canvas(&bitmap);
        canvas.SetSmoothingMode(Gdiplus::SmoothingModeNone);
        canvas.ScaleTransform(2, 2);
        Gdiplus::GraphicsPath shape;
        shape.AddEllipse(2.1f, 1.05f, 11.7f, 13.2f);
        Gdiplus::SolidBrush brush(Gdiplus::Color(255, 255, 0, 0));
        canvas.FillPath(&brush, &shape);
        canvas.Flush(Gdiplus::FlushIntentionSync);
    }
    std::array<BYTE, side * side * 4> pixels{};
    windraw::resolveCoverage2x(samples.data(), pixels.data(), side, side);
    int partial = 0;
    for (std::size_t i = 0; i < pixels.size(); i += 4) {
        assert(pixels[i] == 0 && pixels[i + 1] == 0 && pixels[i + 2] == pixels[i + 3]);
        partial += pixels[i + 3] != 0 && pixels[i + 3] != 255;
    }
    assert(partial >= 12 && pixels[0] == 0);
    std::printf("GDI+ path coverage: %s, resolved %d partially covered edge pixels\n",
                windraw::needsSoftwareCoverage() ? "software fallback" : "native", partial);
    Gdiplus::GdiplusShutdown(graphics);
}
