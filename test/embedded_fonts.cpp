#include "core/embedded_fonts.h"
#include <cstdio>
#include <cstring>

int main(){
    using namespace embedded_fonts;
    if(sourceHanSans.size<12 || std::memcmp(sourceHanSans.data,"OTTO",4)!=0)return 1;
    const std::wstring license(ofl);
    if(license.find(L"Copyright 2014-2025 Adobe")==license.npos ||
       license.find(L"SIL OPEN FONT LICENSE Version 1.1")==license.npos ||
       license.find(L"OTHER DEALINGS IN THE FONT SOFTWARE.")==license.npos)return 1;
    std::puts("Embedded Source Han Sans and its complete font license passed.");
}
