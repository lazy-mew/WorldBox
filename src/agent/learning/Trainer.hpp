//Trainer là lớp stateless điều phối nhịp học: mỗi record() luôn remember(), và cứ trainEverySteps 
//bước thì gọi train() — tách lịch trình khỏi thuật toán DQN.

#pragma once

#include "agent/brain/IBrain.hpp"
#include "agent/core/AgentConfig.hpp"

#include <cstddef>

namespace worldbox::agent {

class Trainer {
public:
    explicit Trainer(const AgentConfig& config) : config_(config) {}

    void record(IBrain& brain, const Transition& transition, std::size_t globalStep) const {
        brain.remember(transition);
        if (globalStep % config_.trainEverySteps == 0) {
            brain.train();
        }
    }

private:
    const AgentConfig& config_;
};

} // namespace worldbox::agent
