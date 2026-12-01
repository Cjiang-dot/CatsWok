#include "core/messages.h"
#include "save_location.h"
#include "save_file.h"
#include <array>
#include <fstream>
#include <string>

namespace player_files {
namespace fs = std::filesystem;

static fs::path previousSave(const fs::path& root) {
    auto last = root / "CatsWok" / "save.txt";
    if (fs::is_regular_file(last)) return last;
    const auto legacy = root / "CatKitchen";
    constexpr std::array versions{"v0.1.6", "v0.1.5", "v0.1.4", "v0.1.3", "v0.1.2", "v0.1.1"};
    for (const char* version : versions) {
        auto candidate = legacy / "previews" / version / "save.txt";
        if (fs::is_regular_file(candidate)) return candidate;
    }
    auto original = legacy / "save.txt";
    return fs::is_regular_file(original) ? original : fs::path{};
}

static fs::path prepare(const Location& location) {
    const auto target = location.directory / "save.txt";
    if (fs::exists(target)) {
        if (!fs::is_regular_file(target)) throw std::runtime_error(msg::invalidSaveFile.utf8());
        return target;
    }
    if (location.previousData.empty()) return target;
    const auto source = previousSave(location.previousData);
    if (!source.empty()) {
        std::ifstream input(source, std::ios::binary);
        if (!input) throw std::runtime_error(msg::previousSaveUnreadable.utf8());
        std::string contents;
        char block[4096];
        do {
            input.read(block, sizeof(block));
            contents.append(block, static_cast<std::size_t>(input.gcount()));
        } while (input);
        if (!input.eof() || input.bad() || !writeAtomic(target, contents))
            throw std::runtime_error(msg::saveImportFailed.utf8());
    }
    return target;
}

Profile::Profile(const Location& location) : lock(location.directory), save(prepare(location)) {}
}
