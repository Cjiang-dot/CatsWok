#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "core/save_file.h"

namespace player_files {
bool replace(const std::filesystem::path& pending, const std::filesystem::path& file) {
    return MoveFileExW(pending.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}
}
