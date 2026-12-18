#pragma once

#include "agent/tasks/ITask.hpp"

#include <algorithm>
#include <cmath>

namespace worldbox::agent {

class BecomeKingTask final : public ITask {
public:
    explicit BecomeKingTask(TaskSpec spec) : spec_(std::move(spec)) {}

    TaskProgress evaluate(const WorldState& world,
                         const AgentSnapshot& agent,
                         std::size_t) const override {
        const auto civ = world.civilization(spec_.targetCivilizationId);
        if (!civ || !civ->alive) {
            return {0.0F, true, false};
        }
        if (civ->leaderId == agent.id ||
            (agent.isKing && agent.civilizationId == civ->id)) {
            return {1.0F, true, true};
        }
        const auto distance = std::abs(civ->capitalX - agent.x) + std::abs(civ->capitalY - agent.y);
        const float proximity = 1.0F / (1.0F + static_cast<float>(distance) / 128.0F);
        const float citizen = agent.civilizationId == civ->id ? 0.35F : 0.0F;
        return {std::min(0.9F, citizen + 0.25F * proximity), false, false};
    }

    TaskObjective objective(const WorldState& world,
                            const AgentSnapshot&,
                            const TaskProgress& progress) const override {
        TaskObjective result;
        result.civilizationId = spec_.targetCivilizationId;
        result.progress = progress.potential;
        result.complete = progress.complete;
        const auto civ = world.civilization(spec_.targetCivilizationId);
        if (civ && civ->alive) {
            result.hasPosition = true;
            result.x = civ->capitalX;
            result.y = civ->capitalY;
        }
        return result;
    }

private:
    TaskSpec spec_;
};

} // namespace worldbox::agent
