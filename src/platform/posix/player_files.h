#pragma once
#include "core/save_location.h"
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <system_error>
#include <sys/file.h>
#include <unistd.h>

namespace desktop {

// Hold an advisory lock beside the save for the lifetime of the session,
// including the initial legacy import.
class PlayerFiles {
public:
    explicit PlayerFiles(const std::filesystem::path& userData) {
        const char* value = std::getenv("CATSWOK_DATA_DIR");
        const std::filesystem::path overrideDir = value ? value : "";
        const auto dir = overrideDir.empty() ? userData / "CatsWok" : overrideDir;
        std::filesystem::create_directories(dir);
        descriptor = ::open((dir / ".lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
        if (descriptor < 0) throw std::system_error(errno, std::generic_category(), "open save lock");
        try {
            if (::flock(descriptor, LOCK_EX | LOCK_NB) != 0)
                throw std::system_error(errno, std::generic_category(), "lock save directory");
            save = playerSaveFile(userData, overrideDir);
        } catch (...) {
            ::close(descriptor);
            throw;
        }
    }
    ~PlayerFiles() { ::close(descriptor); }
    PlayerFiles(const PlayerFiles&) = delete;
    PlayerFiles& operator=(const PlayerFiles&) = delete;
    std::filesystem::path save;
private:
    int descriptor = -1;
};
}
