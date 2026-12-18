#pragma once

#include "agent/core/AgentConfig.hpp"

#include <cstddef>

namespace worldbox::agent {

class RespawnPolicy {
public:
    explicit RespawnPolicy(const AgentConfig& config) : delay_(config.respawnDelayTicks) {}

    std::size_t delayTicks() const noexcept { return delay_; }

private:
    std::size_t delay_;
};

} // namespace worldbox::agent
