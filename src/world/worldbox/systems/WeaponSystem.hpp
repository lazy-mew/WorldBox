#pragma once

#include "core/Agents.hpp"

namespace wb {

struct Sim;
struct Civ;

namespace weapons {

bool enlist(Sim& sim, int agent, Civ& civ);
void refreshTiers(Sim& sim);
float attackPower(const Sim& sim, int agent);
float defensePower(const Sim& sim, int agent);
float weaponEffectiveness(SoldierClass soldierClass, WeaponType weapon);
float movementMultiplier(const Sim& sim, int agent);
float attackRange(const Sim& sim, int agent);
float classAdvantage(uint8_t attacker, uint8_t defender);   // kỵ > cung > bộ > kỵ
float armyPower(const Sim& sim, int civId);

}  // namespace weapons
}  // namespace wb
