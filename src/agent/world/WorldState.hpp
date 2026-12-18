#pragma once

#include "agent/core/AgentConfig.hpp"
#include "agent/core/AgentId.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace worldbox::agent {

struct AgentSnapshot {
    AgentId id = InvalidAgentId;
    bool alive = false;
    Race race = Race::Human;
    int x = 0;
    int y = 0;
    float health = 0.0F;
    float maxHealth = 1.0F;
    std::uint32_t civilizationId = 0;
    bool isKing = false;
    bool canGather = false;
    bool canBuild = false;
    bool canAttack = false;
    bool canClaim = false;
    bool canRecruit = false;
    bool canDiplomacy = false;
    bool enemyNearby = false;
    bool resourceNearby = false;
    bool buildSiteNearby = false;
    std::optional<int> nearestResourceX;
    std::optional<int> nearestResourceY;
    std::optional<AgentId> nearestEnemyId;
    std::optional<int> nearestEnemyX;
    std::optional<int> nearestEnemyY;
    std::uint32_t personalResources = 0;
};

struct CivilizationSnapshot {
    std::uint32_t id = 0;
    bool alive = false;
    std::uint32_t population = 0;
    std::uint32_t leaderId = 0;
    float militaryStrength = 0.0F;
    int capitalX = 0;
    int capitalY = 0;
};

class WorldState {
public:
    virtual ~WorldState() = default;
    virtual std::optional<AgentSnapshot> agent(AgentId id) const = 0;
    virtual std::optional<CivilizationSnapshot> civilization(std::uint32_t id) const = 0;
    virtual bool isExplored(int x, int y) const = 0;
};

} // namespace worldbox::agent
