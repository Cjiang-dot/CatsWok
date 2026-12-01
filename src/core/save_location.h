#pragma once
#include <filesystem>

// Given the OS user-data directory, select the CatsWok save and import the
// newest available CatKitchen preview once. An explicit data directory is
// isolated from both the default save and legacy migration.
std::filesystem::path playerSaveFile(const std::filesystem::path& userData,
                                     const std::filesystem::path& overrideDirectory = {});
