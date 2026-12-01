#include <cstdio>
#include "core/save_file.h"

namespace player_files {
bool replace(const std::filesystem::path& pending, const std::filesystem::path& file) {
    return std::rename(pending.c_str(), file.c_str()) == 0;
}
}
