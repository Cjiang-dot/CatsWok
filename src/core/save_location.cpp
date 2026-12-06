#include "core/messages.h"
#include "save_location.h"
#include "save_file.h"
#include <array>
#include <fstream>
#include <string>

namespace player_files {
namespace fs = std::filesystem;

static fs::path prepare(const Location& location) {
    const auto target = location.directory / "save.txt";
    if (fs::exists(target)) {
        if (!fs::is_regular_file(target)) throw std::runtime_error(msg::invalidSaveFile.utf8());
        return target;
    }
    return target;
}

Profile::Profile(const Location& location) : lock(location.directory), save(prepare(location)) {}
}
