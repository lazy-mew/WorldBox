#pragma once

#include "agent/core/AgentConfig.hpp"
#include "agent/perception/FeatureEncoder.hpp"
#include "agent/perception/Observation.hpp"
#include "agent/world/WorldState.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace worldbox::agent {

struct TaskObjective {
    bool hasPosition = false;
    int x = 0;
    int y = 0;
    std::uint32_t civilizationId = 0;
    float progress = 0.0F;
    bool complete = false;
};

class ObservationBuilder {
public:
    static Observation build(const AgentSnapshot& agent,
                             const std::optional<CivilizationSnapshot>& ownCiv,
                             const std::optional<CivilizationSnapshot>& targetCiv,
                             const TaskObjective& objective,
                             std::size_t deaths) {
        Observation result;
        auto& f = result.features;
        f[0] = FeatureEncoder::normalized(agent.health, 0.0F, std::max(agent.maxHealth, 1.0F));
        f[1] = FeatureEncoder::signedNormalized(static_cast<float>(agent.x), 4096.0F);
        f[2] = FeatureEncoder::signedNormalized(static_cast<float>(agent.y), 4096.0F);
        f[3] = FeatureEncoder::normalized(ownCiv ? static_cast<float>(ownCiv->population) : 0.0F,
                                          0.0F, 10000.0F);
        f[4] = FeatureEncoder::normalized(ownCiv ? ownCiv->militaryStrength : 0.0F,
                                          0.0F, 10000.0F);
        f[5] = agent.isKing ? 1.0F : 0.0F;
        f[6] = FeatureEncoder::normalized(targetCiv ? static_cast<float>(targetCiv->population) : 0.0F,
                                          0.0F, 10000.0F);
        f[7] = FeatureEncoder::normalized(targetCiv ? targetCiv->militaryStrength : 0.0F,
                                          0.0F, 10000.0F);
        f[8] = targetCiv && agent.civilizationId == targetCiv->id ? 1.0F : 0.0F;
        f[9] = targetCiv && targetCiv->alive ? 1.0F : 0.0F;
        f[10] = FeatureEncoder::normalized(objective.progress, 0.0F, 1.0F);
        f[11] = objective.hasPosition
                    ? FeatureEncoder::signedNormalized(static_cast<float>(objective.x - agent.x), 256.0F)
                    : 0.0F;
        f[12] = objective.hasPosition
                    ? FeatureEncoder::signedNormalized(static_cast<float>(objective.y - agent.y), 256.0F)
                    : 0.0F;
        f[13] = agent.enemyNearby ? 1.0F : 0.0F;
        f[14] = agent.resourceNearby ? 1.0F : 0.0F;
        f[15] = agent.buildSiteNearby ? 1.0F : 0.0F;
        f[16] = agent.health <= agent.maxHealth * 0.25F ? 1.0F : 0.0F;
        f[17] = agent.alive ? 1.0F : 0.0F;
        const auto race = static_cast<std::size_t>(agent.race);
        if (race < 4) {
            f[18 + race] = 1.0F;
        }
        f[22] = agent.canGather ? 1.0F : 0.0F;
        f[23] = agent.canBuild ? 1.0F : 0.0F;
        f[24] = agent.canAttack ? 1.0F : 0.0F;
        f[25] = agent.canClaim ? 1.0F : 0.0F;
        f[26] = agent.canRecruit ? 1.0F : 0.0F;
        f[27] = agent.canDiplomacy ? 1.0F : 0.0F;
        f[28] = FeatureEncoder::normalized(static_cast<float>(agent.personalResources), 0.0F, 100.0F);
        f[29] = FeatureEncoder::normalized(static_cast<float>(deaths), 0.0F, 100.0F);
        f[30] = objective.complete ? 1.0F : 0.0F;
        f[31] = ownCiv ? 1.0F : 0.0F;
        return result;
    }
};

} // namespace worldbox::agent
