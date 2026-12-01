#include "core/save_location.h"
#include <fstream>
#include <stdexcept>
#include <string>

namespace fs = std::filesystem;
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
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const fs::path root = fs::path(argv[1]) / "migration";
    if (fs::exists(root)) return 2;
    const auto legacy = root / "CatKitchen";
    writeCoins(legacy / "save.txt", 4);
    writeCoins(legacy / "previews/v0.1.5/save.txt", 5);
    writeCoins(legacy / "previews/v0.1.6/save.txt", 6);
    const auto isolated = playerSaveFile(root, root / "isolated");
    if (isolated != root / "isolated/save.txt" || fs::exists(isolated)) return 1;
    const auto current = playerSaveFile(root);
    if (current != root / "CatsWok/save.txt" || coinsAt(current) != 6) return 1;
    writeCoins(current, 10);
    if (coinsAt(playerSaveFile(root)) != 10 || coinsAt(legacy / "previews/v0.1.6/save.txt") != 6) return 1;
    return 0;
}
