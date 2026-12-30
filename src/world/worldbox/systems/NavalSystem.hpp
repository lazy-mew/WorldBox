#pragma once

namespace wb {
struct Sim;

namespace naval {

void update(Sim& sim, float dt);
float fleetPower(const Sim& sim, int civId);

}  // namespace naval
}  // namespace wb
