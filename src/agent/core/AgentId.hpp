//Định nghĩa kiểu AgentId (uint32_t), sentinel Invalid AgentId = 0, và hash function cho unordered_map


#pragma once

#include <cstdint>
#include <functional>

namespace worldbox::agent {

using AgentId = std::uint32_t;
constexpr AgentId InvalidAgentId = 0;

struct AgentIdHash {
    std::size_t operator()(AgentId id) const noexcept {
        return std::hash<AgentId>{}(id);
    }
};

} // namespace worldbox::agent
