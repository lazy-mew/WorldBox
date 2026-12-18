#pragma once

#include "agent/tasks/ITask.hpp"

#include <algorithm>
#include <cmath>

namespace worldbox::agent {

class ExploreTask final : public ITask {
public:
    explicit ExploreTask(TaskSpec spec) : spec_(std::move(spec)) {}

    TaskProgress evaluate(const WorldState& world,
                         const AgentSnapshot& agent,
                         std::size_t) const override {
        const auto distance = std::abs(spec_.targetX - agent.x) + std::abs(spec_.targetY - agent.y);
        const auto radius = std::max(spec_.radius, 1);
        const bool reached = distance <= radius && world.isExplored(spec_.targetX, spec_.targetY);
        const float progress = distance <= radius
            ? 0.9F
            : 0.9F * (1.0F - std::min(1.0F, static_cast<float>(distance) / 1024.0F));
        return {reached ? 1.0F : progress, reached, reached};
    }

    TaskObjective objective(const WorldState&,
                            const AgentSnapshot&,
                            const TaskProgress& progress) const override {
        return {true, spec_.targetX, spec_.targetY, 0, progress.potential,
                progress.complete};
    }

private:
    TaskSpec spec_;
};

} // namespace worldbox::agent
