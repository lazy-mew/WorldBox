//Bộ chọn não tùy cấu hình 

#pragma once

#include "agent/brain/DQNBrain.hpp"
#include "agent/brain/RandomBrain.hpp"
#include "agent/core/AgentConfig.hpp"

#include <memory>

namespace worldbox::agent {

class BrainFactory {
public:
    static std::unique_ptr<IBrain> create(const AgentConfig& config, std::uint32_t seed) {
        config.validate();
        if (config.brainType == BrainType::Random) {
            return std::make_unique<RandomBrain>(seed);
        }
        return std::make_unique<DQNBrain>(config, seed);
    }
};

} // namespace worldbox::agent
