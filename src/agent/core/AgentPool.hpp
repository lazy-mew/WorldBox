//Container template lưu nhiều agent: vector để iterate nhanh, unordered_map để lookup O(1) theo ID; insert, find, erase (swap-with-last O(1)).
//Nghĩa là có thể tạo nhiều agent chứ không chỉ một, mỗi agent có id riêng

#pragma once

#include "agent/core/AgentId.hpp"

#include <cstddef>
#include <stdexcept>
#include <unordered_map>
#include <utility>
#include <vector>

namespace worldbox::agent {

template <typename T>
class AgentPool {
public:
    T& insert(AgentId id, T value) {
        if (id == InvalidAgentId || indices_.find(id) != indices_.end()) {
            throw std::invalid_argument("agent id is invalid or already in use");
        }
        const auto index = agents_.size();
        agents_.push_back(std::move(value));
        indices_.emplace(id, index);
        return agents_.back();
    }

    T* find(AgentId id) noexcept {
        const auto found = indices_.find(id);
        return found == indices_.end() ? nullptr : &agents_[found->second];
    }

    const T* find(AgentId id) const noexcept {
        const auto found = indices_.find(id);
        return found == indices_.end() ? nullptr : &agents_[found->second];
    }

    bool erase(AgentId id) {
        const auto found = indices_.find(id);
        if (found == indices_.end()) {
            return false;
        }
        const auto index = found->second;
        const auto last = agents_.size() - 1;
        if (index != last) {
            agents_[index] = std::move(agents_[last]);
            indices_.at(agents_[index].id) = index;
        }
        agents_.pop_back();
        indices_.erase(found);
        return true;
    }

    std::vector<T>& values() noexcept { return agents_; }
    const std::vector<T>& values() const noexcept { return agents_; }
    std::size_t size() const noexcept { return agents_.size(); }

private:
    std::vector<T> agents_;
    std::unordered_map<AgentId, std::size_t, AgentIdHash> indices_;
};

} // namespace worldbox::agent
