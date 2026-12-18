//Struct trạng thái của một agent: ID, chủng tộc, chỉ số, task, brain, observation/action trước đó, 
//các bộ đếm và cờ trạng thái (spawn, completed, respawn).

#pragma once

#include "agent/brain/IBrain.hpp"
#include "agent/core/AgentConfig.hpp"
#include "agent/core/AgentId.hpp"
#include "agent/perception/Observation.hpp"
#include "agent/tasks/ITask.hpp"

#include <cstddef>
#include <memory>
#include <optional>

namespace worldbox::agent {

struct Agent {
    AgentId id = InvalidAgentId;
    Race race = Race::Human;
    AgentStats stats{};
    int respawnX = 0;
    int respawnY = 0;
    TaskSpec taskSpec;
    std::unique_ptr<ITask> task;
    std::unique_ptr<IBrain> brain;
    std::optional<Observation> previousObservation;
    ActionMask previousActionMask{};
    ActionIndex previousAction = 0;
    TaskProgress previousTaskProgress{};
    std::size_t elapsedTicks = 0;
    std::size_t deaths = 0;
    std::size_t completedEpisodes = 0;
    std::size_t respawnTicksRemaining = 0;
    bool hasPreviousStep = false;
    bool awaitingSpawn = true;
    bool spawnRequested = false;
    bool completed = false;
    bool taskSucceeded = false;
};

} // namespace worldbox::agent
