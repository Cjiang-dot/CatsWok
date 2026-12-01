#pragma once
#include <filesystem>

namespace player_files {
// Publish a completed save on the same filesystem as the destination.
bool replace(const std::filesystem::path& pending, const std::filesystem::path& file);
}
