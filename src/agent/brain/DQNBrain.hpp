#pragma once

#include "agent/brain/IBrain.hpp"
#include "agent/core/AgentConfig.hpp"
#include "agent/learning/ReplayBuffer.hpp"

#include <deque>
#include <random>
#include <vector>

namespace worldbox::agent {

class DQNBrain final : public IBrain {
public:
    explicit DQNBrain(AgentConfig config, std::uint32_t seed = 0);

    ActionIndex selectAction(const Observation& observation,
                             const ActionMask& validActions) override;
    void remember(const Transition& transition) override;
    bool train() override;
    void save(std::ostream& output) const override;
    void load(std::istream& input) override;
    float explorationRate() const noexcept override { return epsilon_; }

    std::size_t replaySize() const noexcept { return replay_.size(); }

private:
    struct ForwardResult {
        std::vector<float> hidden;
        std::vector<float> preActivation;
        std::array<float, LearnedActionCount> output{};
    };

    struct NoisyNetwork {
        std::vector<float> inputWeights;
        std::vector<float> inputBias;
        std::vector<float> outputWeights;
        std::vector<float> outputBias;
        std::vector<float> inputWeightNoise;
        std::vector<float> inputBiasNoise;
        std::vector<float> outputWeightNoise;
        std::vector<float> outputBiasNoise;
    };

    ForwardResult forward(const std::vector<float>& inputWeights,
                          const std::vector<float>& inputBias,
                          const std::vector<float>& outputWeights,
                          const std::vector<float>& outputBias,
                          const Observation& observation) const;
    NoisyNetwork sampleNoisyNetwork(bool target);
    void copyTargetNetwork();
    void recordNStep(const Transition& transition);
    void replayNStepSequence();

    AgentConfig config_;
    ReplayBuffer replay_;
    std::mt19937 random_;
    float epsilon_ = 0.0F;
    std::size_t trainingSteps_ = 0;
    static constexpr std::size_t NStepSize = 3;
    std::deque<Transition> pendingTransitions_;
    std::vector<float> onlineInputWeights_;
    std::vector<float> onlineInputBias_;
    std::vector<float> onlineOutputWeights_;
    std::vector<float> onlineOutputBias_;
    std::vector<float> onlineInputWeightSigma_;
    std::vector<float> onlineInputBiasSigma_;
    std::vector<float> onlineOutputWeightSigma_;
    std::vector<float> onlineOutputBiasSigma_;
    std::vector<float> targetInputWeights_;
    std::vector<float> targetInputBias_;
    std::vector<float> targetOutputWeights_;
    std::vector<float> targetOutputBias_;
    std::vector<float> targetInputWeightSigma_;
    std::vector<float> targetInputBiasSigma_;
    std::vector<float> targetOutputWeightSigma_;
    std::vector<float> targetOutputBiasSigma_;
};

} // namespace worldbox::agent
