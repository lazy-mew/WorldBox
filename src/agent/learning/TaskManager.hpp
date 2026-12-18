// Chưa hiểu file này lắm 

#pragma once

#include "agent/perception/ObservationBuilder.hpp"
#include "agent/tasks/ITask.hpp"
#include "agent/world/WorldState.hpp"

namespace worldbox::agent {

class TaskManager {
public:
    static TaskProgress evaluate(const ITask& task,
                                 const WorldState& world,
                                 const AgentSnapshot& agent,
                                 std::size_t elapsedTicks) {
        return task.evaluate(world, agent, elapsedTicks);
    }

    static TaskObjective objective(const ITask& task,
                                   const WorldState& world,
                                   const AgentSnapshot& agent,
                                   const TaskProgress& progress) {
        return task.objective(world, agent, progress);
    }
};

} // namespace worldbox::agent
