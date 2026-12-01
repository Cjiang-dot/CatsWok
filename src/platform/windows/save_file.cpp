#include "core/messages.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include "core/save_file.h"
#include "core/save_location.h"
#include <algorithm>
#include <atomic>

namespace player_files {
namespace fs = std::filesystem;

DirectoryLock::DirectoryLock(const fs::path& directory) {
    fs::create_directories(directory);
    const HANDLE file = CreateFileW((directory / L".lock").c_str(), GENERIC_READ | GENERIC_WRITE,
                                    0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const auto error = GetLastError();
        if (error == ERROR_SHARING_VIOLATION || error == ERROR_LOCK_VIOLATION) throw InUse();
        throw std::system_error(error, std::system_category(), msg::saveLockFailed.utf8());
    }
    handle = reinterpret_cast<std::intptr_t>(file);
}
DirectoryLock::~DirectoryLock() { CloseHandle(reinterpret_cast<HANDLE>(handle)); }

bool writeAtomic(const fs::path& file, std::string_view contents) {
    const auto dir = file.has_parent_path() ? file.parent_path() : fs::path(L".");
    std::error_code error;
    fs::create_directories(dir, error);
    if (error) return false;

    static std::atomic<unsigned> sequence{0};
    fs::path pending;
    HANDLE output;
    do {
        pending = dir / (L".catswok-" + std::to_wstring(GetCurrentProcessId()) + L"-" +
                         std::to_wstring(sequence++) + L".tmp");
        output = CreateFileW(pending.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    } while (output == INVALID_HANDLE_VALUE && GetLastError() == ERROR_FILE_EXISTS);
    if (output == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    while (!contents.empty()) {
        const auto count = static_cast<DWORD>(std::min<std::size_t>(contents.size(), 65536));
        DWORD written = 0;
        if (!WriteFile(output, contents.data(), count, &written, nullptr) || !written) { ok = false; break; }
        contents.remove_prefix(written);
    }
    if (ok) ok = FlushFileBuffers(output) != 0;
    if (!CloseHandle(output)) ok = false;
    if (!ok || !MoveFileExW(pending.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(pending.c_str());
        return false;
    }
    return true;
}
}
