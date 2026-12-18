#pragma once

#include "agent/perception/ObservationBuilder.hpp"
#include "agent/world/WorldState.hpp"

#include <string>

namespace worldbox::agent {

struct TaskProgress {
    float potential = 0.0F;
    bool complete = false;
    bool success = false;
};

struct TaskSpec {
    std::string type;
    std::string title;
    std::uint32_t targetCivilizationId = 0;
    int targetX = 0;
    int targetY = 0;
    int radius = 4;
    std::size_t durationTicks = 0;
    std::uint32_t resourceGoal = 100;
};

class ITask {
public:
    virtual ~ITask() = default;
    virtual TaskProgress evaluate(const WorldState& world,
                                 const AgentSnapshot& agent,
                                 std::size_t elapsedTicks) const = 0;
    virtual TaskObjective objective(const WorldState& world,
                                    const AgentSnapshot& agent,
                                    const TaskProgress& progress) const = 0;
};

} // namespace worldbox::agent
