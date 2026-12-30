//Lớp ảo chung cho cả baseline và Não RL 
#pragma once

#include <stdexcept>

#include "agent/action/ActionSpace.hpp"
#include "agent/learning/ReplayBuffer.hpp"

#include <iosfwd>

namespace worldbox::agent {

// File kinh nghiệm cũ không khớp cấu trúc mạng hiện tại (đổi kích thước quan sát / lớp ẩn...).
class IncompatibleExperienceError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

class IBrain {
public:
    virtual ~IBrain() = default;
    virtual ActionIndex selectAction(const Observation& observation,
                                    const ActionMask& validActions) = 0;
    virtual void remember(const Transition& transition) = 0;
    virtual bool train() = 0;
    virtual void save(std::ostream& output) const = 0;
    virtual void load(std::istream& input) = 0;
    virtual float explorationRate() const noexcept = 0;
};

} // namespace worldbox::agent
