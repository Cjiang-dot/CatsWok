#pragma once
#include "core/messages.h"
#include <cstdint>
#include <filesystem>
#include <stdexcept>

namespace player_files {

struct Location {
    std::filesystem::path directory;
    // Previous user-data root. An empty root selects an isolated profile.
    std::filesystem::path previousData;
};

struct InUse : std::runtime_error {
    InUse() : std::runtime_error(msg::saveAlreadyOpen.utf8()) {}
};

class DirectoryLock {
public:
    explicit DirectoryLock(const std::filesystem::path& directory);
    ~DirectoryLock();
    DirectoryLock(const DirectoryLock&) = delete;
    DirectoryLock& operator=(const DirectoryLock&) = delete;
private:
    std::intptr_t handle;
};

// Keep both editions from writing the same profile during migration or play.
class Profile {
    DirectoryLock lock;
public:
    explicit Profile(const Location& location);
    const std::filesystem::path save;
};
}
