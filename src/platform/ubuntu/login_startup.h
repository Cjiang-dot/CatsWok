#pragma once
#include <glib.h>
#include <glib/gstdio.h>
#include <cerrno>
#include <filesystem>
#include <memory>
#include <string>

namespace login_startup {

inline std::filesystem::path entryPath() {
    std::filesystem::path config(g_get_user_config_dir());
    if (!config.is_absolute()) {
        const char* home = g_get_home_dir();
        if (!home || !g_path_is_absolute(home)) return {};
        config = std::filesystem::path(home) / ".config";
    }
    return config / "autostart" / "org.catswok.DesktopPet.desktop";
}

using KeyFile = std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)>;
inline constexpr char group[] = G_KEY_FILE_DESKTOP_GROUP;
inline constexpr char gnomeEnabled[] = "X-GNOME-Autostart-enabled";

inline bool enabled() {
    const auto path = entryPath();
    if (path.empty()) return false;
    const KeyFile file(g_key_file_new(), g_key_file_unref);
    if (!g_key_file_load_from_file(file.get(), path.c_str(), G_KEY_FILE_NONE, nullptr) ||
        !g_key_file_has_key(file.get(), group, G_KEY_FILE_DESKTOP_KEY_EXEC, nullptr) ||
        g_key_file_get_boolean(file.get(), group, G_KEY_FILE_DESKTOP_KEY_HIDDEN, nullptr)) return false;
    return !g_key_file_has_key(file.get(), group, gnomeEnabled, nullptr) ||
           g_key_file_get_boolean(file.get(), group, gnomeEnabled, nullptr);
}

inline std::string execCommand(const std::string& path) {
    // Exec quoting is applied after the desktop file's string escape sequences.
    // GKeyFile supplies the outer escaping when it serializes this value.
    // Keep the program name resolvable before the launcher expands %% in the path.
    std::string command = "/usr/bin/env -- \"";
    for (char c : path) {
        if (c == '%') command += '%';
        if (c == '"' || c == '\\' || c == '$' || c == '`') command += '\\';
        command += c;
    }
    return command + '"';
}

inline bool setEnabled(bool enabled, const char* appName) {
    const auto path = entryPath();
    if (path.empty()) return false;
    if (!enabled) return g_unlink(path.c_str()) == 0 || errno == ENOENT;

    std::error_code error;
    const auto executable = std::filesystem::read_symlink("/proc/self/exe", error);
    if (error || !executable.is_absolute() || !g_utf8_validate(executable.c_str(), -1, nullptr) ||
        !g_file_test(executable.c_str(), G_FILE_TEST_IS_EXECUTABLE)) return false;
    if (g_mkdir_with_parents(path.parent_path().c_str(), 0700) != 0) return false;

    const KeyFile file(g_key_file_new(), g_key_file_unref);
    g_key_file_set_string(file.get(), group, G_KEY_FILE_DESKTOP_KEY_TYPE, G_KEY_FILE_DESKTOP_TYPE_APPLICATION);
    g_key_file_set_string(file.get(), group, G_KEY_FILE_DESKTOP_KEY_NAME, appName);
    g_key_file_set_string(file.get(), group, G_KEY_FILE_DESKTOP_KEY_EXEC, execCommand(executable.string()).c_str());
    g_key_file_set_string(file.get(), group, G_KEY_FILE_DESKTOP_KEY_TRY_EXEC, executable.c_str());
    g_key_file_set_boolean(file.get(), group, G_KEY_FILE_DESKTOP_KEY_TERMINAL, FALSE);
    g_key_file_set_boolean(file.get(), group, gnomeEnabled, TRUE);
    return g_key_file_save_to_file(file.get(), path.c_str(), nullptr);
}

} // namespace login_startup
