#pragma once

#include "agent/tasks/ITask.hpp"

#include <algorithm>

namespace worldbox::agent {

class SurviveTask final : public ITask {
public:
    explicit SurviveTask(TaskSpec spec) : spec_(std::move(spec)) {}

    TaskProgress evaluate(const WorldState&,
                         const AgentSnapshot&,
                         std::size_t elapsedTicks) const override {
        const auto duration = std::max<std::size_t>(spec_.durationTicks, 1);
        const float progress = std::min(1.0F, static_cast<float>(elapsedTicks) /
                                                static_cast<float>(duration));
        return {progress, progress >= 1.0F, progress >= 1.0F};
    }

    TaskObjective objective(const WorldState&,
                            const AgentSnapshot&,
                            const TaskProgress& progress) const override {
        TaskObjective result;
        result.progress = progress.potential;
        result.complete = progress.complete;
        return result;
    }

private:
    TaskSpec spec_;
};

} // namespace worldbox::agent
