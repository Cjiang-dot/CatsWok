#pragma once
#include <array>
#include <cstddef>
#include <string_view>

namespace svg_asset {
enum class Op { move, line, cubic, close };
struct Command { Op op; std::array<float,6> p{}; };
inline constexpr unsigned none=0x1000000;
struct Layer {
    const Command* commands;
    std::size_t count;
    unsigned fill, stroke;
    float width;
    float fillOpacity=1,strokeOpacity=1;
    bool fixedAlpha=false;
    std::array<float,4> ellipse{}; // cx, cy, rx, ry; nonzero radii identify an ellipse.
};
struct Asset {
    std::string_view name;
    const Layer* layers;
    std::size_t count;
};
}
