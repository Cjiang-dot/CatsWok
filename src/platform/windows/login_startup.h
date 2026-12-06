#pragma once
#include <windows.h>
#include <algorithm>
#include <string>

namespace login_startup {

inline constexpr wchar_t runKey[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
inline constexpr wchar_t entry[] = L"CatsWok";

inline bool enabled() {
    DWORD bytes = 0;
    return RegGetValueW(HKEY_CURRENT_USER, runKey, entry, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) == ERROR_SUCCESS &&
           bytes > sizeof(wchar_t);
}

inline std::wstring executablePath() {
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD count = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
        if (!count) return {};
        if (count < path.size()) {
            path.resize(count);
            return path;
        }
        if (path.size() == 32768) return {};
        path.resize(std::min<std::size_t>(path.size() * 2, 32768));
    }
}

inline bool setEnabled(bool enabled) {
    if (!enabled) {
        const auto result = RegDeleteKeyValueW(HKEY_CURRENT_USER, runKey, entry);
        return result == ERROR_SUCCESS || result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND;
    }

    const auto path = executablePath();
    if (path.empty()) return false;
    const auto command = L"\"" + path + L"\"";
    // The Windows Run key accepts command lines up to 260 characters.
    if (command.size() > MAX_PATH) return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, runKey, entry, REG_SZ, command.c_str(),
                          DWORD((command.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
}

} // namespace login_startup
