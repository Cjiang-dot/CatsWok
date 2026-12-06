#pragma once
#include "core/game.h"
#include "core/head_projection.h"
namespace character {
inline const Skin& active(){return *plugins::content().baseRig;}
inline const Skin& selected(const Game& g){
 auto& e=(*g.registry)[g.inventory.slot(plugins::Kind::character)];
 return e.rig?*e.rig:active();
}
}
