#include "save_location.h"
#include <array>

std::filesystem::path playerSaveFile(const std::filesystem::path& userData,
                                     const std::filesystem::path& overrideDirectory) {
    namespace fs = std::filesystem;
    if (!overrideDirectory.empty()) return overrideDirectory / "save.txt";

    const auto destination = userData / "CatsWok" / "save.txt";
    if (fs::exists(destination)) return destination;

    const auto legacy = userData / "CatKitchen";
    constexpr std::array versions{"v0.1.6", "v0.1.5", "v0.1.4", "v0.1.3", "v0.1.2", "v0.1.1"};
    auto source = legacy / "save.txt";
    for (const char* version : versions) {
        auto candidate = legacy / "previews" / version / "save.txt";
        if (fs::is_regular_file(candidate)) {
            source = std::move(candidate);
            break;
        }
    }
    if (fs::is_regular_file(source)) {
        fs::create_directories(destination.parent_path());
        // Hosts serialize startup before entering this function.
        const auto staging = destination.parent_path() / "import.tmp";
        fs::copy_file(source, staging, fs::copy_options::overwrite_existing);
        fs::rename(staging, destination);
    }
    return destination;
}
