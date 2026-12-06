#pragma once
#include "content_registry.h"
#include "zip_reader.h"
namespace plugins {
namespace fs = std::filesystem;
fs::path builtinDirectory();
zip_reader::Files packageFiles(const fs::path &);
zip_reader::Files archiveFiles(std::string_view);
Pack validate(const zip_reader::Files &, PackInfo &, const std::vector<std::string> &languages);
std::shared_ptr<const ContentRegistry> discover(const fs::path &builtin, const fs::path &user,
                                                const std::vector<std::string> &languages, bool game = true);
bool configure(const fs::path &, const std::vector<Preference> &);
void initialize(const fs::path &user);
} // namespace plugins
