#include "core/messages.h"
#include "core/save_file.h"
#include "core/save_location.h"
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>

namespace player_files {
namespace fs = std::filesystem;

// Only newly created directories receive the private mode.
static void createPrivateDirectory(const fs::path& dir) {
    if (dir.empty() || fs::is_directory(dir)) return;
    const auto parent = dir.parent_path();
    if (parent != dir) createPrivateDirectory(parent);
    if (::mkdir(dir.c_str(), 0700) == 0) return;
    const int error = errno;
    if (error == EEXIST && fs::is_directory(dir)) return;
    throw std::system_error(error, std::generic_category(), msg::saveDirectoryCreationFailed.utf8());
}

DirectoryLock::DirectoryLock(const fs::path& directory) {
    createPrivateDirectory(directory);
    const auto path = directory / ".lock";
    // A newly created inode needs to be reopened for flock on some shared filesystems.
    const int created = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (created >= 0) ::close(created);
    else if (errno != EEXIST) throw std::system_error(errno, std::generic_category(), msg::saveLockCreationFailed.utf8());
    const int fd = ::open(path.c_str(), O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) throw std::system_error(errno, std::generic_category(), msg::saveLockOpenFailed.utf8());
    if (::flock(fd, LOCK_EX | LOCK_NB) != 0) {
        const int error = errno;
        ::close(fd);
        if (error == EWOULDBLOCK || error == EAGAIN) throw InUse();
        throw std::system_error(error, std::generic_category(), msg::saveLockFailed.utf8());
    }
    handle = fd;
}
DirectoryLock::~DirectoryLock() { ::close(static_cast<int>(handle)); }

bool writeAtomic(const fs::path& file, std::string_view contents) {
    const auto dir = file.has_parent_path() ? file.parent_path() : fs::path(".");
    try { createPrivateDirectory(dir); }
    catch (const std::system_error&) { return false; }
    auto pending = (dir / ".catswok-save-XXXXXX").string();
    const int fd = ::mkstemp(pending.data());
    if (fd < 0) return false;
    bool ok = true;
    while (!contents.empty()) {
        const auto written = ::write(fd, contents.data(), contents.size());
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) { ok = false; break; }
        contents.remove_prefix(static_cast<std::size_t>(written));
    }
    if (ok) ok = ::fsync(fd) == 0;
    if (::close(fd) != 0) ok = false;
    if (!ok || std::rename(pending.c_str(), file.c_str()) != 0) {
        ::unlink(pending.c_str());
        return false;
    }
    // The rename is committed. Some filesystems do not support syncing directories.
    const int parent = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parent >= 0) { ::fsync(parent); ::close(parent); }
    return true;
}
}
