#pragma once

#include "agent/action/ActionBus.hpp"
#include "agent/core/AgentConfig.hpp"
#include "agent/core/AgentPool.hpp"
#include "agent/learning/ExperienceStore.hpp"
#include "agent/learning/RewardShaper.hpp"
#include "agent/learning/Trainer.hpp"
#include "agent/spawning/AgentSpawner.hpp"
#include "agent/spawning/RespawnPolicy.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace worldbox::agent {

class WorldState;

struct AgentStatus {
    AgentId id = InvalidAgentId;
    Race race = Race::Human;
    std::string taskType;
    float taskProgress = 0.0F;
    float explorationRate = 0.0F;
    std::size_t deaths = 0;
    std::size_t completedEpisodes = 0;
    bool awaitingSpawn = false;
    bool completed = false;
    bool taskSucceeded = false;
};

class AgentSystem {
public:
    explicit AgentSystem(AgentConfig config = {});

    AgentId spawnAgent(const SpawnRequest& request);
    void update(const WorldState& world);
    void saveAll() const;
    bool forgetAgent(AgentId id);
    std::optional<AgentStatus> status(AgentId id) const;
    std::vector<AgentStatus> statuses() const;

    ActionBus& actionBus() noexcept { return actionBus_; }
    const ActionBus& actionBus() const noexcept { return actionBus_; }
    std::size_t size() const noexcept { return agents_.size(); }

private:
    AgentId allocateId(const std::optional<AgentId>& requested);
    void updateAgent(Agent& agent, const WorldState& world);
    void enqueueSpawn(Agent& agent);
    void recordStep(Agent& agent,
                    const Observation& nextObservation,
                    const ActionMask& nextMask,
                    const TaskProgress& progress,
                    bool died);
    void finishEpisode(Agent& agent);

    AgentConfig config_;
    ActionBus actionBus_;
    AgentPool<Agent> agents_;
    Trainer trainer_;
    RewardShaper rewardShaper_;
    ExperienceStore experienceStore_;
    RespawnPolicy respawnPolicy_;
    AgentId nextId_ = 1;
    std::size_t globalSteps_ = 0;
};

} // namespace worldbox::agent
