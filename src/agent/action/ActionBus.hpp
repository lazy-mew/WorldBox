#pragma once

#include "agent/action/Action.hpp"

#include <mutex>
#include <queue>
#include <utility>
#include <vector>

namespace worldbox::agent {

//AgentSystem không bao giờ sửa WorldState trực tiếp. Nó chỉ publish, còn có được thực hiện hay ko là do host
class ActionBus {
public:
    void publish(Action action) {
        std::lock_guard<std::mutex> lock(mutex_);
        actions_.push(std::move(action));
    }

    std::vector<Action> drain() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::vector<Action> result;
        result.reserve(actions_.size());
        while (!actions_.empty()) {
            result.push_back(std::move(actions_.front()));
            actions_.pop();
        }
        return result;
    }

    void clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        std::queue<Action> empty;
        actions_.swap(empty);
    }

private:
    std::mutex mutex_;
    std::queue<Action> actions_;
};

} // namespace worldbox::agent
