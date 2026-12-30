#pragma once

#include "agent/action/Action.hpp"
#include "agent/core/Agent.hpp"
#include "agent/tasks/ITask.hpp"

#include <optional>

namespace worldbox::agent {

struct SpawnRequest {
    int x = 0;
    int y = 0;
    Race race = Race::Human;
    AgentStats stats{};
    TaskSpec task;
    std::optional<AgentId> persistentId;
};

class AgentSpawner {
public:
    static Action spawnAction(const Agent& agent) {
        Action action;
        action.actor = agent.id;
        action.kind = ActionKind::Spawn;
        action.targetX = agent.respawnX;
        action.targetY = agent.respawnY;
        action.race = agent.race;
        action.stats = agent.stats;
        action.name = agent.taskSpec.title;
        return action;
    }
};

} // namespace worldbox::agent
