#include "agent/AgentSystem.hpp"

#include "agent/brain/BrainFactory.hpp"
#include "agent/learning/TaskManager.hpp"
#include "agent/perception/ObservationBuilder.hpp"
#include "agent/tasks/TaskRegistry.hpp"
#include "agent/world/WorldState.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <utility>

namespace worldbox::agent {
namespace {

void validateSpawn(const SpawnRequest& request) {
    const auto race = static_cast<std::uint8_t>(request.race);
    if (race > static_cast<std::uint8_t>(Race::Dwarf) ||
        !std::isfinite(request.stats.maxHealth) || request.stats.maxHealth <= 0.0F ||
        !std::isfinite(request.stats.attack) || request.stats.attack < 0.0F ||
        !std::isfinite(request.stats.speed) || request.stats.speed <= 0.0F ||
        !std::isfinite(request.stats.intelligence) || request.stats.intelligence < 0.0F) {
        throw std::invalid_argument("invalid agent race or base stats");
    }
}

} // namespace

AgentSystem::AgentSystem(AgentConfig config)
    : config_(std::move(config)),
      trainer_(config_),
      rewardShaper_(config_),
      experienceStore_(config_.experienceDirectory),
      respawnPolicy_(config_) {
    config_.validate();
}

AgentId AgentSystem::allocateId(const std::optional<AgentId>& requested) {
    if (requested) {
        if (*requested == InvalidAgentId || agents_.find(*requested) != nullptr) {
            throw std::invalid_argument("requested persistent agent id is invalid or in use");
        }
        if (*requested >= nextId_ && *requested < std::numeric_limits<AgentId>::max()) {
            nextId_ = *requested + 1;
        }
        return *requested;
    }
    while (nextId_ != InvalidAgentId && agents_.find(nextId_) != nullptr) {
        if (nextId_ == std::numeric_limits<AgentId>::max()) {
            throw std::overflow_error("agent id space is exhausted");
        }
        ++nextId_;
    }
    if (nextId_ == InvalidAgentId || nextId_ == std::numeric_limits<AgentId>::max()) {
        throw std::overflow_error("agent id space is exhausted");
    }
    return nextId_++;
}

AgentId AgentSystem::spawnAgent(const SpawnRequest& request) {
    validateSpawn(request);
    auto task = TaskRegistry::create(request.task);
    const AgentId id = allocateId(request.persistentId);

    Agent agent;
    agent.id = id;
    agent.race = request.race;
    agent.stats = request.stats;
    agent.respawnX = request.x;
    agent.respawnY = request.y;
    agent.taskSpec = request.task;
    if (agent.taskSpec.title.empty()) {
        agent.taskSpec.title = agent.taskSpec.type;
    }
    agent.task = std::move(task);
    const auto seed = config_.randomSeed == 0 ? id : config_.randomSeed + id;
    agent.brain = BrainFactory::create(config_, seed);
    experienceStore_.load(id, *agent.brain);
    auto& stored = agents_.insert(id, std::move(agent));
    enqueueSpawn(stored);
    return id;
}

void AgentSystem::enqueueSpawn(Agent& agent) {
    actionBus_.publish(AgentSpawner::spawnAction(agent));
    agent.awaitingSpawn = true;
    agent.spawnRequested = true;
    agent.respawnTicksRemaining = 0;
    agent.hasPreviousStep = false;
    agent.previousObservation.reset();
}

void AgentSystem::update(const WorldState& world) {
    for (auto& agent : agents_.values()) {
        updateAgent(agent, world);
    }
}

void AgentSystem::updateAgent(Agent& agent, const WorldState& world) {
    if (agent.completed) {
        return;
    }

    if (agent.awaitingSpawn) {
        if (agent.respawnTicksRemaining > 0) {
            --agent.respawnTicksRemaining;
            if (agent.respawnTicksRemaining > 0) {
                return;
            }
        }
        if (!agent.spawnRequested) {
            enqueueSpawn(agent);
            return;
        }
        const auto spawned = world.agent(agent.id);
        if (!spawned || !spawned->alive) {
            return;
        }
        agent.awaitingSpawn = false;
        agent.spawnRequested = false;
    }

    const auto current = world.agent(agent.id);
    if (!current || !current->alive) {
        AgentSnapshot dead = current.value_or(AgentSnapshot{});
        dead.id = agent.id;
        dead.alive = false;
        dead.race = agent.race;
        if (!current) {
            dead.x = agent.respawnX;
            dead.y = agent.respawnY;
        }
        const auto targetCiv = agent.taskSpec.targetCivilizationId != 0
                                   ? world.civilization(agent.taskSpec.targetCivilizationId)
                                   : std::nullopt;
        const auto progress = TaskManager::evaluate(*agent.task, world, dead, agent.elapsedTicks);
        const auto objective = TaskManager::objective(*agent.task, world, dead, progress);
        const auto observation = ObservationBuilder::build(
            dead, std::nullopt, targetCiv, objective, agent.deaths);
        recordStep(agent, observation, ActionMask{}, progress, true);
        ++agent.deaths;
        finishEpisode(agent);
        if (progress.complete) {
            agent.completed = true;
            agent.taskSucceeded = progress.success;
            return;
        }
        agent.respawnTicksRemaining = respawnPolicy_.delayTicks();
        agent.awaitingSpawn = true;
        agent.spawnRequested = false;
        agent.hasPreviousStep = false;
        agent.previousObservation.reset();
        return;
    }

    ++agent.elapsedTicks;
    const auto ownCiv = current->civilizationId != 0
                            ? world.civilization(current->civilizationId)
                            : std::nullopt;
    const auto targetCiv = agent.taskSpec.targetCivilizationId != 0
                               ? world.civilization(agent.taskSpec.targetCivilizationId)
                               : std::nullopt;
    const auto progress = TaskManager::evaluate(*agent.task, world, *current, agent.elapsedTicks);
    const auto objective = TaskManager::objective(*agent.task, world, *current, progress);
    const auto observation = ObservationBuilder::build(
        *current, ownCiv, targetCiv, objective, agent.deaths,
        agent.taskSpec.targetCivilizationId != 0 && current->civilizationId != 0
            ? world.relation(current->civilizationId, agent.taskSpec.targetCivilizationId)
            : RelationSnapshot{});
    const auto validActions = ActionSpace::validActions(*current, objective);
    recordStep(agent, observation, validActions, progress, false);

    if (progress.complete) {
        agent.completed = true;
        agent.taskSucceeded = progress.success;
        finishEpisode(agent);
        return;
    }

    const ActionIndex selected = agent.brain->selectAction(observation, validActions);
    actionBus_.publish(ActionSpace::toWorldAction(agent.id, selected, *current, objective));
    agent.previousObservation = observation;
    agent.previousActionMask = validActions;
    agent.previousAction = selected;
    agent.previousTaskProgress = progress;
    agent.hasPreviousStep = true;
}

void AgentSystem::recordStep(Agent& agent,
                             const Observation& nextObservation,
                             const ActionMask& nextMask,
                             const TaskProgress& progress,
                             bool died) {
    if (!agent.hasPreviousStep || !agent.previousObservation) {
        return;
    }
    const float reward = rewardShaper_.shape(agent.previousTaskProgress.potential,
                                             progress.potential,
                                             progress.success,
                                             died);
    Transition transition;
    transition.state = *agent.previousObservation;
    transition.action = agent.previousAction;
    transition.reward = reward;
    transition.nextState = nextObservation;
    transition.done = progress.complete || died;
    transition.nextMask = nextMask;
    trainer_.record(*agent.brain, transition, ++globalSteps_);
    agent.hasPreviousStep = false;
    agent.previousObservation.reset();
}

void AgentSystem::finishEpisode(Agent& agent) {
    ++agent.completedEpisodes;
    if (agent.completedEpisodes % config_.saveEveryEpisodes == 0) {
        experienceStore_.save(agent.id, *agent.brain);
    }
}

void AgentSystem::saveAll() const {
    for (const auto& agent : agents_.values()) {
        experienceStore_.save(agent.id, *agent.brain);
    }
}

bool AgentSystem::forgetAgent(AgentId id) {
    const auto* agent = agents_.find(id);
    if (agent == nullptr) return false;
    experienceStore_.save(id, *agent->brain);
    return agents_.erase(id);
}

std::optional<AgentStatus> AgentSystem::status(AgentId id) const {
    const auto* agent = agents_.find(id);
    if (agent == nullptr) {
        return std::nullopt;
    }
    return AgentStatus{id,
                       agent->race,
                       agent->taskSpec.title,
                       agent->previousTaskProgress.potential,
                       agent->brain->explorationRate(),
                       agent->deaths,
                       agent->completedEpisodes,
                       agent->awaitingSpawn,
                       agent->completed,
                       agent->taskSucceeded};
}

std::vector<AgentStatus> AgentSystem::statuses() const {
    std::vector<AgentStatus> result;
    result.reserve(agents_.size());
    for (const auto& agent : agents_.values()) {
        result.push_back(*status(agent.id));
    }
    return result;
}

} // namespace worldbox::agent
