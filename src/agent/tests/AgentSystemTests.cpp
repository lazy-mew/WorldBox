#include "agent/AgentSystem.hpp"
#include "agent/brain/DQNBrain.hpp"
#include "agent/io/AgentLoad.hpp"
#include "agent/io/AgentSave.hpp"
#include "agent/world/WorldState.hpp"

#include <chrono>
#include <filesystem>
#include <iostream>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace {

using namespace worldbox::agent;

void require(bool condition, const char* message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

class TestWorld final : public WorldState {
public:
    std::unordered_map<AgentId, AgentSnapshot> agents;
    std::unordered_map<std::uint32_t, CivilizationSnapshot> civilizations;

    std::optional<AgentSnapshot> agent(AgentId id) const override {
        const auto found = agents.find(id);
        return found == agents.end() ? std::nullopt
                                     : std::optional<AgentSnapshot>(found->second);
    }

    std::optional<CivilizationSnapshot> civilization(std::uint32_t id) const override {
        const auto found = civilizations.find(id);
        return found == civilizations.end() ? std::nullopt
                                            : std::optional<CivilizationSnapshot>(found->second);
    }

    bool isExplored(int, int) const override { return true; }
};

void testDqnTrainingAndPersistence() {
    AgentConfig config;
    config.batchSize = 2;
    config.replayCapacity = 8;
    config.hiddenSize = 8;
    DQNBrain brain(config, 17);
    Transition transition;
    transition.action = ActionSpace::Wait;
    transition.reward = 1.0F;
    transition.nextMask.fill(true);
    brain.remember(transition);
    brain.remember(transition);
    require(brain.train(), "DQN should train when a full batch is available");
    require(brain.replaySize() == 2, "DQN should retain its replay entries");

    std::stringstream storage(std::ios::in | std::ios::out | std::ios::binary);
    brain.save(storage);
    storage.seekg(0);
    DQNBrain restored(config, 19);
    restored.load(storage);
    require(restored.replaySize() == 2, "DQN restore should retain replay entries");

    ActionMask onlyWait{};
    onlyWait[ActionSpace::Wait] = true;
    require(restored.selectAction(Observation{}, onlyWait) == ActionSpace::Wait,
            "DQN must choose the only valid action");
}

void testSpawnAndRespawnAtConfiguredLocation() {
    const auto stamp = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    const auto directory = std::filesystem::temp_directory_path() /
                           ("worldbox_agent_runtime_test_" + std::to_string(stamp));
    std::error_code error;

    AgentConfig config;
    config.experienceDirectory = directory;
    config.batchSize = 1;
    config.replayCapacity = 8;
    config.hiddenSize = 8;
    config.respawnDelayTicks = 1;

    AgentSystem system(config);
    SpawnRequest request;
    request.x = 21;
    request.y = 34;
    request.race = Race::Elf;
    request.stats.maxHealth = 125.0F;
    request.task.type = "survive";
    request.task.title = "survive";
    request.task.durationTicks = 100;
    request.persistentId = 42;
    const auto id = system.spawnAgent(request);

    auto actions = system.actionBus().drain();
    require(actions.size() == 1, "spawn should publish exactly one command");
    require(actions[0].kind == ActionKind::Spawn, "initial command should spawn an agent");
    require(actions[0].actor == id, "spawn command should carry the controller ID");
    require(actions[0].targetX == request.x && actions[0].targetY == request.y,
            "spawn command should use the configured location");
    require(actions[0].race == request.race, "spawn command should use the configured race");
    require(actions[0].stats.maxHealth == request.stats.maxHealth,
            "spawn command should preserve configured stats");

    TestWorld world;
    AgentSnapshot snapshot;
    snapshot.id = id;
    snapshot.alive = true;
    snapshot.race = request.race;
    snapshot.health = 125.0F;
    snapshot.maxHealth = 125.0F;
    world.agents[id] = snapshot;
    system.update(world);
    actions = system.actionBus().drain();
    require(actions.size() == 1, "active agent should publish one decision");
    require(actions[0].kind != ActionKind::Spawn, "active agent should not spawn twice");

    world.agents[id].alive = false;
    system.update(world);
    require(std::filesystem::exists(directory / "agent_42.bin"),
            "death should persist agent experience");
    system.saveAll();
    const auto status = system.status(id);
    require(status && status->deaths == 1, "status should report the death");
    require(system.statuses().size() == 1, "status list should include the agent");

    system.update(world);
    actions = system.actionBus().drain();
    require(actions.size() == 1 && actions[0].kind == ActionKind::Spawn,
            "respawn should publish a spawn command");
    require(actions[0].targetX == request.x && actions[0].targetY == request.y,
            "respawn should use the original location");

    std::filesystem::remove_all(directory, error);
    require(!error, "temporary experience data should be removed");
}

} // namespace

int main() {
    testDqnTrainingAndPersistence();
    testSpawnAndRespawnAtConfiguredLocation();
    std::cout << "Agent runtime tests passed\n";
}
