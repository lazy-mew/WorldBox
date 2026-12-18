//ring buffer cố định dung lượng, validate mọi transition khi push, sample ngẫu nhiên không thay thế, 
//hỗ trợ serialize qua entries()/restore().

#pragma once

#include "agent/action/Action.hpp"
#include "agent/action/ActionSpace.hpp"
#include "agent/perception/Observation.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <random>
#include <stdexcept>
#include <vector>

namespace worldbox::agent {

//đơn vị cơ bản của DQN
struct Transition {
    Observation state;
    ActionIndex action = 0;
    float reward = 0.0F;
    Observation nextState;
    bool done = false;
    ActionMask nextMask{};
};

class ReplayBuffer {
public:
    explicit ReplayBuffer(std::size_t capacity, std::uint32_t seed = 0)
        : capacity_(capacity), random_(seed) {
        if (capacity_ == 0) {
            throw std::invalid_argument("replay buffer capacity must be positive");
        }
        entries_.reserve(capacity_);
    }

    void push(const Transition& transition) {
        if (transition.action >= LearnedActionCount) {
            throw std::invalid_argument("transition action index is out of range");
        }
        if (!std::isfinite(transition.reward)) {
            throw std::invalid_argument("transition reward must be finite");
        }
        for (const auto value : transition.state.features) {
            if (!std::isfinite(value)) {
                throw std::invalid_argument("transition state features must be finite");
            }
        }
        for (const auto value : transition.nextState.features) {
            if (!std::isfinite(value)) {
                throw std::invalid_argument("transition next-state features must be finite");
            }
        }
        if (entries_.size() < capacity_) {
            entries_.push_back(transition);
        } else {
            entries_[next_] = transition;
        }
        next_ = (next_ + 1) % capacity_;
    }

    std::vector<Transition> sample(std::size_t count) {
        if (count > entries_.size()) {
            throw std::invalid_argument("sample size exceeds replay buffer contents");
        }
        std::vector<std::size_t> indices(entries_.size());
        for (std::size_t i = 0; i < indices.size(); ++i) {
            indices[i] = i;
        }
        std::shuffle(indices.begin(), indices.end(), random_);
        std::vector<Transition> result;
        result.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            result.push_back(entries_[indices[i]]);
        }
        return result;
    }

    const std::vector<Transition>& entries() const noexcept { return entries_; }
    std::size_t nextIndex() const noexcept { return next_; }
    std::size_t capacity() const noexcept { return capacity_; }
    std::size_t size() const noexcept { return entries_.size(); }

    void restore(std::vector<Transition> entries, std::size_t next) {
        if (entries.size() > capacity_ || next >= capacity_) {
            throw std::runtime_error("invalid replay buffer data");
        }
        for (const auto& entry : entries) {
            if (entry.action >= LearnedActionCount) {
                throw std::runtime_error("invalid action in replay buffer data");
            }
        }
        entries_ = std::move(entries);
        next_ = next;
    }

private:
    std::size_t capacity_;
    std::size_t next_ = 0;
    std::vector<Transition> entries_;
    std::mt19937 random_;
};

} // namespace worldbox::agent
