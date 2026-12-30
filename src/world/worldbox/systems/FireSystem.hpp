#pragma once
#include "systems/Sim.hpp"

namespace wb {
namespace firesys {

void ignite(Sim& s, int tile);
void meteorImpact(Sim& s, float x, float y);
void update(Sim& s, float dt);   // lửa lan, cây mọc lại, bão tuyết, thiên thạch, hiệu ứng

}  // namespace firesys
}  // namespace wb
