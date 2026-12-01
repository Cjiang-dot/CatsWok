#pragma once
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace i18n::detail {
struct Text {const wchar_t* wide;const char* utf8;};
struct Catalog {std::string_view tag;const Text* entries;};

// Build the active message table once, filling individual gaps in preference order.
void resolve(const Catalog* catalogs,std::size_t count,const std::vector<std::string>& preferences,
             Text* output,std::size_t messages);
}
