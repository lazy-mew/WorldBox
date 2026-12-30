#pragma once
#include "systems/Sim.hpp"

namespace wb {
namespace agentsys {

// Tạo cư dân mới (civ = 0: chưa có vương quốc)
int  spawn(Sim& s, int race, float x, float y, int civ, float age);
void update(Sim& s, float dt);      // FSM: IDLE -> GATHER -> RETURN -> BUILD -> FIGHT -> REPRODUCE ...
void sweepDead(Sim& s);
void kill(Sim& s, int i);



}  // namespace agentsys
}  // namespace wb
