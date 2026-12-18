//RewardShaper tính reward = -stepPenalty + scale·Δpotential + completion(if success) + deathPenalty(if died), clamp ±100, dùng potential-based 
//shaping để khuyến khích tiến bộ nhanh.

#pragma once

#include "agent/core/AgentConfig.hpp"

#include <algorithm>

namespace worldbox::agent {

class RewardShaper {
public:
    explicit RewardShaper(const AgentConfig& config) : config_(config) {}

    float shape(float previousPotential,
                float currentPotential,
                bool successful,
                bool died) const noexcept {
        float reward = -config_.rewardStepPenalty +
                       config_.rewardProgressScale * (currentPotential - previousPotential);
        if (successful) {
            reward += config_.rewardCompletion;
        }
        if (died) {
            reward += config_.rewardDeathPenalty;
        }
        return std::clamp(reward, -100.0F, 100.0F);
    }

private:
    const AgentConfig& config_;
};

} // namespace worldbox::agent
