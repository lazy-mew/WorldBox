#pragma once

#include "agent/core/AgentConfig.hpp"
#include "agent/core/AgentId.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace worldbox::agent {

// 9 loại hành động, nhưng Spawn chỉ để cấu hình, không dùng cho LearnedActionCount
enum class ActionKind : std::uint8_t {
    Wait,
    MoveTo,
    Gather,
    Build,
    Attack,
    Claim,
    Recruit,
    Diplomacy,
    Spawn
};

constexpr std::size_t LearnedActionCount = 8;

struct Action {
    AgentId actor = InvalidAgentId;
    ActionKind kind = ActionKind::Wait;
    int targetX = 0;
    int targetY = 0;
    std::uint32_t targetId = 0;
    float amount = 0.0F;
    Race race = Race::Human;
    AgentStats stats{};
    std::string name;
};

} // namespace worldbox::agent
