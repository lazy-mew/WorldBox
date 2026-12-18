#pragma once

#include "agent/tasks/ITask.hpp"

#include <algorithm>

namespace worldbox::agent {

class GatherResourcesTask final : public ITask {
public:
    explicit GatherResourcesTask(TaskSpec spec) : spec_(std::move(spec)) {}

    TaskProgress evaluate(const WorldState&,
                         const AgentSnapshot& agent,
                         std::size_t) const override {
        const auto goal = std::max<std::uint32_t>(spec_.resourceGoal, 1);
        const float progress = std::min(1.0F, static_cast<float>(agent.personalResources) /
                                                static_cast<float>(goal));
        return {progress, progress >= 1.0F, progress >= 1.0F};
    }

    TaskObjective objective(const WorldState&,
                            const AgentSnapshot& agent,
                            const TaskProgress& progress) const override {
        TaskObjective result;
        result.progress = progress.potential;
        result.complete = progress.complete;
        if (agent.nearestResourceX && agent.nearestResourceY) {
            result.hasPosition = true;
            result.x = *agent.nearestResourceX;
            result.y = *agent.nearestResourceY;
        }
        return result;
    }

private:
    TaskSpec spec_;
};

} // namespace worldbox::agent
