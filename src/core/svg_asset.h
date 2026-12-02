#pragma once
#include <array>
#include <cstddef>

namespace svg_asset {
enum class Op { move, line, cubic, close };
struct Command { Op op; std::array<float,6> p{}; };
inline constexpr unsigned none=0x1000000;
struct Layer {
    const Command* commands;
    std::size_t count;
    unsigned fill, stroke;
    float width;
};
}
