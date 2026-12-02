#pragma once
#include "catswok_characters.inc"
#include "core/head_projection.h"
#include <cstdlib>

namespace character {
inline const Skin& active(){
    static const Skin* selected=[]{
        if(const char* key=std::getenv("CATSWOK_CHARACTER"))
            if(const auto* found=compiled::find(key))return found;
        const auto* black=compiled::find("black-cat");
        return black?black:&compiled::skins[0];
    }();
    return *selected;
}
}
