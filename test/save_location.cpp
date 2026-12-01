#include "core/save_location.h"
#include "core/save_file.h"
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#ifndef _WIN32
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace fs = std::filesystem;
static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
static void writeCoins(const fs::path& file, int coins) {
    fs::create_directories(file.parent_path());
    std::ofstream out(file);
    out << "coins " << coins << '\n';
    if (!out) throw std::runtime_error("fixture write failed");
}
static int coinsAt(const fs::path& file) {
    std::ifstream in(file);
    std::string key;
    int value = 0;
    if (!(in >> key >> value) || key != "coins") throw std::runtime_error("unexpected save");
    return value;
}
static bool profileIsLocked(const player_files::Location& target) {
    try { player_files::Profile other(target); }
    catch (const player_files::InUse&) { return true; }
    return false;
}

static bool concurrentWriterBlocked(const player_files::Location& target, char* executable) {
#ifdef _WIN32
    return profileIsLocked(target); // CreateFile share modes also apply to a second handle in this process.
#else
    // Run a fresh process, as when the player opens the other edition.
    auto directory = target.directory.string();
    char probe[] = "--lock-probe";
    char* arguments[] = {executable, probe, directory.data(), nullptr};
    pid_t child;
    if (posix_spawnp(&child, executable, nullptr, nullptr, arguments, environ) != 0) return false;
    int status = 0;
    pid_t result;
    do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
    return result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
#endif
}

int main(int argc, char** argv) {
#ifndef _WIN32
    if (argc == 3 && std::string_view(argv[1]) == "--lock-probe")
        return profileIsLocked({argv[2], {}}) ? 0 : 1;
#endif
    if (argc != 2) return 2;
    const fs::path root = fs::path(argv[1]) / "migration";
    if (fs::exists(root)) return 2;
    const auto legacy = root / "CatKitchen";
    writeCoins(legacy / "save.txt", 4);
    writeCoins(legacy / "previews/v0.1.5/save.txt", 5);
    writeCoins(legacy / "previews/v0.1.6/save.txt", 6);
    const player_files::Location target{root / "Saved Games/CatsWok", root};
    {
        player_files::Profile isolated({root / "isolated", {}});
        require(isolated.save == root / "isolated/save.txt" && !fs::exists(isolated.save), "isolated profile imported player data");
        player_files::Profile profile(target);
        require(profile.save == target.directory / "save.txt" && coinsAt(profile.save) == 6, "newest preview did not migrate");
        require(concurrentWriterBlocked(target, argv[0]), "another player instance acquired the active save");
        writeCoins(profile.save, 10);
    }
    writeCoins(root / "CatsWok/save.txt", 9);
    {
        player_files::Profile current(target);
        require(coinsAt(current.save) == 10 && coinsAt(legacy / "previews/v0.1.6/save.txt") == 6, "reopening changed an existing save");
    }
    player_files::Profile upgraded({root / "Application Support/org.catswok.DesktopPet", root});
    require(coinsAt(upgraded.save) == 9 && coinsAt(root / "CatsWok/save.txt") == 9, "previous release did not take precedence");
    player_files::Profile xdg({root / "CatsWok", root});
    require(coinsAt(xdg.save) == 9, "existing XDG save changed");
    const auto blocked = root / "blocked" / "save.txt";
    writeCoins(blocked / "original", 11);
    require(!player_files::writeAtomic(blocked, "coins 12\n") && coinsAt(blocked / "original") == 11,
            "failed replacement disturbed existing data");
    for (const auto& entry : fs::directory_iterator(blocked.parent_path()))
        require(entry.path() == blocked, "failed replacement left a staging file");
    return 0;
}
