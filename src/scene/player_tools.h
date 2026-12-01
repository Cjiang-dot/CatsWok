#pragma once
#include "core/player_tools.h"

namespace desktop::tools {
inline constexpr auto title = kitchen::debugTools ? L"GM" : L"重新开始";
inline constexpr auto restart = kitchen::debugTools ? L"重置存档，重新开始" : L"重新开始";
inline constexpr auto addCoins = L"加 1000 金币";
inline constexpr auto confirmTitle = L"重新开始游戏？";
inline constexpr auto confirmMessage = L"确认后会清空金币、已购物品、图鉴和当前锅。";
inline constexpr auto confirmButton = L"重新开始";
inline constexpr auto cancel = L"取消";
inline constexpr auto saveError = L"存档写入失败，进度已保留。";

inline std::wstring description(const Game& game) {
    if constexpr (kitchen::debugTools) return L"当前金币：" + std::to_wstring(game.coins);
    return L"从初始状态重新玩，会清空当前进度。";
}
}
