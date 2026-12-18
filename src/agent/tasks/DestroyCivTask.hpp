#pragma once

#include "agent/tasks/ITask.hpp"

namespace worldbox::agent {

class DestroyCivTask final : public ITask {
public:
    explicit DestroyCivTask(TaskSpec spec) : spec_(std::move(spec)) {}

    TaskProgress evaluate(const WorldState& world,
                         const AgentSnapshot&,
                         std::size_t) const override {
        const auto civ = world.civilization(spec_.targetCivilizationId);
        if (!civ || !civ->alive || civ->population == 0) {
            return {1.0F, true, true};
        }
        const float remaining = static_cast<float>(civ->population) /
                                (static_cast<float>(civ->population) + 100.0F);
        return {1.0F - remaining, false, false};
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
