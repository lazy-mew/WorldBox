#include "systems/WeaponSystem.hpp"

#include <algorithm>
#include <limits>

#include "systems/Sim.hpp"

namespace wb {
namespace weapons {
namespace {

struct SoldierProfile {
    SoldierClass type;
    WeaponType weapon;
    int facility;
    int researchLevel;
    float attack;
    float defense;
    float speed;
    float range;
};

const SoldierProfile& profile(SoldierClass type) {
    static const SoldierProfile profiles[] = {
        {UNIT_INFANTRY, WEAPON_LONGSWORD, BLD_GARRISON, 0, 1.0f, 1.0f, 1.0f, 1.4f},
        {UNIT_ROYAL_GUARD, WEAPON_LONGSWORD, BLD_CASTLE, 2, 1.15f, 1.65f, 0.9f, 1.4f},
        {UNIT_ARCHER, WEAPON_BOW, BLD_ARCHERY_RANGE, 1, 0.9f, 0.75f, 0.95f, 5.5f},
        {UNIT_CAVALRY, WEAPON_LONGSWORD, BLD_STABLE, 2, 1.5f, 1.05f, 1.45f, 1.7f},
    };
    const int index = std::clamp((int)type - 1, 0, 3);
    return profiles[index];
}

SoldierClass classFor(const Agents& agents, int agent) {
    const SoldierClass type = (SoldierClass)agents.soldierClass[agent];
    return type == UNIT_NONE ? UNIT_INFANTRY : type;
}

int trainedTier(const Sim& sim, const Civ& civ) {
    const int military = sim.knowledge.level(civ.id, knowledge::Domain::Military);
    return std::clamp(std::min({(int)civ.era, (int)civ.equipTier, military}), 0, kEraCount - 1);
}

}  // namespace

float weaponEffectiveness(SoldierClass soldierClass, WeaponType weapon) {
    if (soldierClass == UNIT_NONE || weapon == WEAPON_NONE) return 1.0f;
    return profile(soldierClass).weapon == weapon ? 1.0f : 0.5f;
}

bool enlist(Sim& sim, int agent, Civ& civ) {
    Agents& agents = sim.ag;
    if (agent < 0 || agent >= (int)agents.size() || !civ.alive ||
        agents.civ[agent] != civ.id || agents.role[agent] != ROLE_WORKER ||
        (agents.flags[agent] & F_DEAD) || agents.age[agent] < kAdultAge) return false;
    const int militaryLevel = sim.knowledge.level(civ.id, knowledge::Domain::Military);
    SoldierClass selected = UNIT_NONE;
    int selectedCount = std::numeric_limits<int>::max();
    for (int candidate = UNIT_INFANTRY; candidate < UNIT_CLASS_COUNT; ++candidate) {
        const SoldierProfile& unit = profile((SoldierClass)candidate);
        const bool hasTrainingSite = civ.bcount[unit.facility] > 0 ||
            (candidate == UNIT_INFANTRY && civ.bcount[BLD_BARRACKS] > 0);
        if (!hasTrainingSite || militaryLevel < unit.researchLevel) continue;

        int count = 0;
        for (size_t other = 0; other < agents.size(); ++other)
            if (agents.role[other] == ROLE_SOLDIER && agents.civ[other] == civ.id &&
                agents.soldierClass[other] == candidate) ++count;
        if (count < selectedCount) {
            selected = (SoldierClass)candidate;
            selectedCount = count;
        }
    }
    if (selected == UNIT_NONE) return false;

    const SoldierProfile& unit = profile(selected);
    const int tier = trainedTier(sim, civ);
    agents.soldierClass[agent] = (uint8_t)selected;
    agents.soldierTier[agent] = (uint8_t)tier;
    agents.weaponType[agent] = (uint8_t)unit.weapon;
    agents.armorTier[agent] = (uint8_t)tier;
    return true;
}

void refreshTiers(Sim& sim) {
    Agents& agents = sim.ag;
    for (size_t i = 0; i < agents.size(); ++i) {
        if (agents.role[i] != ROLE_SOLDIER) continue;
        const Civ* civ = sim.civ(agents.civ[i]);
        if (!civ || !civ->alive) continue;
        const int tier = trainedTier(sim, *civ);
        agents.soldierTier[i] = (uint8_t)tier;
        agents.armorTier[i] = (uint8_t)tier;
    }
}

float attackPower(const Sim& sim, int agent) {
    const Agents& agents = sim.ag;
    if (agent < 0 || agent >= (int)agents.size()) return 0;
    const SoldierClass type = classFor(agents, agent);
    const int tier = std::clamp((int)agents.soldierTier[agent], 0, kEraCount - 1);
    const WeaponType weapon = (WeaponType)agents.weaponType[agent];
    return profile(type).attack * weaponEffectiveness(type, weapon) * sim.cfg.eras[tier].attack;
}

float defensePower(const Sim& sim, int agent) {
    const Agents& agents = sim.ag;
    if (agent < 0 || agent >= (int)agents.size()) return 1.0f;
    const SoldierClass type = classFor(agents, agent);
    const int tier = std::clamp((int)agents.armorTier[agent], 0, kEraCount - 1);
    return profile(type).defense * sim.cfg.eras[tier].defense * (1.0f + 0.04f * tier);
}

float movementMultiplier(const Sim& sim, int agent) {
    if (agent < 0 || agent >= (int)sim.ag.size()) return 1.0f;
    return profile(classFor(sim.ag, agent)).speed;
}

float attackRange(const Sim& sim, int agent) {
    if (agent < 0 || agent >= (int)sim.ag.size()) return 1.4f;
    return profile(classFor(sim.ag, agent)).range;
}

float classAdvantage(uint8_t a, uint8_t d) {
    if (a == UNIT_CAVALRY && d == UNIT_ARCHER) return 1.4f;
    if (a == UNIT_INFANTRY && d == UNIT_CAVALRY) return 1.25f;
    if (a == UNIT_ARCHER && d == UNIT_INFANTRY) return 1.25f;
    return 1.0f;
}

float armyPower(const Sim& sim, int civId) {
    float power = 0;
    for (size_t i = 0; i < sim.ag.size(); ++i) {
        if ((sim.ag.flags[i] & F_DEAD) || sim.ag.civ[i] != civId || sim.ag.role[i] != ROLE_SOLDIER) continue;
        power += attackPower(sim, (int)i) * 0.65f + defensePower(sim, (int)i) * 0.35f;
    }
    return power;
}

}  // namespace weapons
}  // namespace wb
