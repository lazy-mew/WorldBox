#pragma once

#include "agent/AgentSystem.hpp"
#include "agent/perception/Observation.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>
#include <string>
#include <vector>

namespace wb {

struct Sim;

class AgentIntegration {
public:
    explicit AgentIntegration(std::filesystem::path experienceDirectory);

    worldbox::agent::AgentId spawnExplorer(const Sim& sim, int race);
    worldbox::agent::AgentId spawnExplorerAt(Sim& sim, int race, float x, float y,
                                              const std::string& name);
    void update(Sim& sim);
    void saveAll() const;
    void reconcileAfterLoad(Sim& sim);
    void resetForNewWorld();
    // Vector quan sát hiện tại của một agent (dùng để gỡ lỗi / kiểm thử); nullopt nếu agent không có trong thế giới.
    std::optional<worldbox::agent::Observation> observationOf(const Sim& sim, worldbox::agent::AgentId id) const;
    std::size_t size() const;
    std::optional<worldbox::agent::AgentStatus> statusOf(worldbox::agent::AgentId id) const;
    std::vector<worldbox::agent::AgentStatus> statuses() const;

private:
    worldbox::agent::AgentConfig config_;
    std::unique_ptr<worldbox::agent::AgentSystem> agents_;
    std::size_t exploredWidth_ = 0;
    std::size_t exploredHeight_ = 0;
    std::vector<std::uint8_t> explored_;
    std::unordered_map<worldbox::agent::AgentId, std::pair<float, float>> lastPositions_;   // để tính vận tốc
};

} // namespace wb
