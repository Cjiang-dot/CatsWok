#pragma once
#include "messages.h"
#include <cstddef>
#include <string>

namespace embedded_fonts {
struct Bytes {const unsigned char* data; std::size_t size;};
extern const Bytes sourceHanSans;
extern const wchar_t ofl[];

inline std::wstring notices() {
    return std::wstring(msg::sourceHanSansOfl.wide())+L"\n\n"+ofl+L"\n\n"+msg::kurocatLicense.wide();
}
}
