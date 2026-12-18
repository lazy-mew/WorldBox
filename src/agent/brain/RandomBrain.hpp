//chọn 1 điểm bắt đầu ngẫu nhiên, rồi quét vòng tròn qua 8 action, trả về action hợp lệ đầu tiên. 
//Nếu không có action nào hợp lệ (mask toàn false) → throw. 
//Cách này không thiên vị action nào (khác với "quét từ 0 lên" sẽ luôn ưu tiên Wait).

#pragma once

#include "agent/brain/IBrain.hpp"

#include <random>
#include <stdexcept>
#include <string>

namespace worldbox::agent {

class RandomBrain final : public IBrain {
public:
    explicit RandomBrain(std::uint32_t seed = 0) : random_(seed) {}

    ActionIndex selectAction(const Observation&, const ActionMask& validActions) override {
        std::uniform_int_distribution<std::size_t> distribution(0, LearnedActionCount - 1);
        const auto start = distribution(random_);
        for (std::size_t offset = 0; offset < LearnedActionCount; ++offset) {
            const auto candidate = (start + offset) % LearnedActionCount;
            if (validActions[candidate]) {
                return static_cast<ActionIndex>(candidate);
            }
        }
        throw std::invalid_argument("no valid action available");
    }

    void remember(const Transition&) override {}
    bool train() override { return false; }
    float explorationRate() const noexcept override { return 1.0F; }

    void save(std::ostream& output) const override {
        output << "RANDOM_BRAIN_V1\n" << random_ << '\n';
        if (!output) {
            throw std::runtime_error("failed to save random brain state");
        }
    }

    void load(std::istream& input) override {
        std::string magic;
        input >> magic;
        if (magic != "RANDOM_BRAIN_V1") {
            throw std::runtime_error("invalid random brain data");
        }
        input >> random_;
        if (!input) {
            throw std::runtime_error("truncated random brain data");
        }
    }

private:
    std::mt19937 random_;
};

} // namespace worldbox::agent
