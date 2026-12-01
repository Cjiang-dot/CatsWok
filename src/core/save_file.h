#pragma once
#include <filesystem>
#include <string_view>

namespace player_files {
// Stage and flush the complete contents beside the destination, then replace it.
bool writeAtomic(const std::filesystem::path& file, std::string_view contents);
}
