#include "agent/brain/DQNBrain.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <istream>
#include <limits>
#include <ostream>
#include <stdexcept>
#include <string>

namespace worldbox::agent {
namespace {

template <typename T>
void writeValue(std::ostream& output, const T& value) {
    output.write(reinterpret_cast<const char*>(&value), sizeof(T));
    if (!output) {
        throw std::runtime_error("failed to write DQN experience data");
    }
}

template <typename T>
T readValue(std::istream& input) {
    T value{};
    input.read(reinterpret_cast<char*>(&value), sizeof(T));
    if (!input) {
        throw std::runtime_error("truncated DQN experience data");
    }
    return value;
}

void writeVector(std::ostream& output, const std::vector<float>& values) {
    for (const auto value : values) {
        writeValue(output, value);
    }
}

void readVector(std::istream& input, std::vector<float>& values) {
    for (auto& value : values) {
        value = readValue<float>(input);
        if (!std::isfinite(value)) {
            throw std::runtime_error("non-finite weight in DQN experience data");
        }
    }
}

void writeObservation(std::ostream& output, const Observation& observation) {
    for (const auto value : observation.features) {
        writeValue(output, value);
    }
}

Observation readObservation(std::istream& input) {
    Observation observation;
    for (auto& value : observation.features) {
        value = readValue<float>(input);
        if (!std::isfinite(value)) {
            throw std::runtime_error("non-finite observation in replay data");
        }
    }
    return observation;
}

} // namespace

DQNBrain::DQNBrain(AgentConfig config, std::uint32_t seed)
    : config_(std::move(config)),
      replay_(config_.replayCapacity, seed),
      random_(seed),
      epsilon_(config_.epsilonStart),
      onlineInputWeights_(config_.hiddenSize * ObservationSize),
      onlineInputBias_(config_.hiddenSize),
      onlineOutputWeights_(LearnedActionCount * config_.hiddenSize),
      onlineOutputBias_(LearnedActionCount, 0.0F),
      targetInputWeights_(config_.hiddenSize * ObservationSize),
      targetInputBias_(config_.hiddenSize),
      targetOutputWeights_(LearnedActionCount * config_.hiddenSize),
      targetOutputBias_(LearnedActionCount, 0.0F) {
    config_.validate();
    const float inputLimit = std::sqrt(6.0F / static_cast<float>(ObservationSize + config_.hiddenSize));
    const float outputLimit = std::sqrt(
        6.0F / static_cast<float>(config_.hiddenSize + LearnedActionCount));
    std::uniform_real_distribution<float> inputDistribution(-inputLimit, inputLimit);
    std::uniform_real_distribution<float> outputDistribution(-outputLimit, outputLimit);
    for (auto& weight : onlineInputWeights_) {
        weight = inputDistribution(random_);
    }
    for (auto& weight : onlineOutputWeights_) {
        weight = outputDistribution(random_);
    }
    copyTargetNetwork();
}

DQNBrain::ForwardResult DQNBrain::forward(const std::vector<float>& inputWeights,
                                          const std::vector<float>& inputBias,
                                          const std::vector<float>& outputWeights,
                                          const std::vector<float>& outputBias,
                                          const Observation& observation) const {
    ForwardResult result;
    result.hidden.resize(config_.hiddenSize);
    result.preActivation.resize(config_.hiddenSize);
    for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
        float value = inputBias[hidden];
        const auto offset = hidden * ObservationSize;
        for (std::size_t feature = 0; feature < ObservationSize; ++feature) {
            value += inputWeights[offset + feature] * observation.features[feature];
        }
        result.preActivation[hidden] = value;
        result.hidden[hidden] = std::max(0.0F, value);
    }
    for (std::size_t action = 0; action < LearnedActionCount; ++action) {
        float value = outputBias[action];
        const auto offset = action * config_.hiddenSize;
        for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
            value += outputWeights[offset + hidden] * result.hidden[hidden];
        }
        result.output[action] = value;
    }
    return result;
}

ActionIndex DQNBrain::selectAction(const Observation& observation,
                                  const ActionMask& validActions) {
    std::vector<ActionIndex> candidates;
    candidates.reserve(LearnedActionCount);
    for (std::size_t index = 0; index < validActions.size(); ++index) {
        if (validActions[index]) {
            candidates.push_back(static_cast<ActionIndex>(index));
        }
    }
    if (candidates.empty()) {
        throw std::invalid_argument("no valid action available for DQN");
    }
    std::uniform_real_distribution<float> chance(0.0F, 1.0F);
    if (chance(random_) < epsilon_) {
        std::uniform_int_distribution<std::size_t> pick(0, candidates.size() - 1);
        return candidates[pick(random_)];
    }

    const auto values = forward(onlineInputWeights_, onlineInputBias_,
                                onlineOutputWeights_, onlineOutputBias_, observation).output;
    auto best = candidates.front();
    for (const auto action : candidates) {
        if (values[action] > values[best]) {
            best = action;
        }
    }
    return best;
}

void DQNBrain::remember(const Transition& transition) {
    replay_.push(transition);
}

bool DQNBrain::train() {
    if (replay_.size() < config_.batchSize) {
        return false;
    }
    const auto batch = replay_.sample(config_.batchSize);
    std::vector<float> gradInputWeights(onlineInputWeights_.size(), 0.0F);
    std::vector<float> gradInputBias(onlineInputBias_.size(), 0.0F);
    std::vector<float> gradOutputWeights(onlineOutputWeights_.size(), 0.0F);
    std::vector<float> gradOutputBias(onlineOutputBias_.size(), 0.0F);

    for (const auto& transition : batch) {
        const auto current = forward(onlineInputWeights_, onlineInputBias_,
                                     onlineOutputWeights_, onlineOutputBias_, transition.state);
        float targetValue = transition.reward;
        if (!transition.done) {
            const auto future = forward(targetInputWeights_, targetInputBias_,
                                        targetOutputWeights_, targetOutputBias_,
                                        transition.nextState).output;
            float bestFuture = -std::numeric_limits<float>::infinity();
            for (std::size_t action = 0; action < LearnedActionCount; ++action) {
                if (transition.nextMask[action]) {
                    bestFuture = std::max(bestFuture, future[action]);
                }
            }
            if (std::isfinite(bestFuture)) {
                targetValue += config_.gamma * bestFuture;
            }
        }
        const float error = current.output[transition.action] - targetValue;
        const float outputGradient = 2.0F * error / static_cast<float>(batch.size());
        const auto outputOffset = static_cast<std::size_t>(transition.action) * config_.hiddenSize;
        for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
            gradOutputWeights[outputOffset + hidden] += outputGradient * current.hidden[hidden];
            const float hiddenGradient =
                outputGradient * onlineOutputWeights_[outputOffset + hidden] *
                (current.preActivation[hidden] > 0.0F ? 1.0F : 0.0F);
            gradInputBias[hidden] += hiddenGradient;
            const auto inputOffset = hidden * ObservationSize;
            for (std::size_t feature = 0; feature < ObservationSize; ++feature) {
                gradInputWeights[inputOffset + feature] +=
                    hiddenGradient * transition.state.features[feature];
            }
        }
        gradOutputBias[transition.action] += outputGradient;
    }

    const auto applyGradient = [this](std::vector<float>& weights,
                                      const std::vector<float>& gradient) {
        for (std::size_t i = 0; i < weights.size(); ++i) {
            weights[i] -= config_.learningRate * gradient[i];
            if (!std::isfinite(weights[i])) {
                throw std::runtime_error("DQN training produced a non-finite weight");
            }
        }
    };
    applyGradient(onlineInputWeights_, gradInputWeights);
    applyGradient(onlineInputBias_, gradInputBias);
    applyGradient(onlineOutputWeights_, gradOutputWeights);
    applyGradient(onlineOutputBias_, gradOutputBias);

    epsilon_ = std::max(config_.epsilonMinimum, epsilon_ * config_.epsilonDecay);
    ++trainingSteps_;
    if (trainingSteps_ % config_.targetUpdateInterval == 0) {
        copyTargetNetwork();
    }
    return true;
}

void DQNBrain::copyTargetNetwork() {
    targetInputWeights_ = onlineInputWeights_;
    targetInputBias_ = onlineInputBias_;
    targetOutputWeights_ = onlineOutputWeights_;
    targetOutputBias_ = onlineOutputBias_;
}

void DQNBrain::save(std::ostream& output) const {
    static constexpr char magic[] = "WBDQN002";
    output.write(magic, sizeof(magic) - 1);
    writeValue(output, static_cast<std::uint32_t>(ObservationSize));
    writeValue(output, static_cast<std::uint32_t>(LearnedActionCount));
    writeValue(output, static_cast<std::uint64_t>(config_.hiddenSize));
    writeValue(output, static_cast<std::uint64_t>(config_.replayCapacity));
    writeValue(output, epsilon_);
    writeValue(output, static_cast<std::uint64_t>(trainingSteps_));
    writeVector(output, onlineInputWeights_);
    writeVector(output, onlineInputBias_);
    writeVector(output, onlineOutputWeights_);
    writeVector(output, onlineOutputBias_);

    writeValue(output, static_cast<std::uint64_t>(replay_.size()));
    writeValue(output, static_cast<std::uint64_t>(replay_.nextIndex()));
    for (const auto& transition : replay_.entries()) {
        writeObservation(output, transition.state);
        writeValue(output, transition.action);
        writeValue(output, transition.reward);
        writeObservation(output, transition.nextState);
        writeValue(output, static_cast<std::uint8_t>(transition.done ? 1 : 0));
        for (const auto valid : transition.nextMask) {
            writeValue(output, static_cast<std::uint8_t>(valid ? 1 : 0));
        }
    }
}

void DQNBrain::load(std::istream& input) {
    char magic[8]{};
    input.read(magic, sizeof(magic));
    if (!input || std::string(magic, sizeof(magic)) != "WBDQN002") {
        throw std::runtime_error("invalid DQN experience data");
    }
    if (readValue<std::uint32_t>(input) != ObservationSize ||
        readValue<std::uint32_t>(input) != LearnedActionCount ||
        readValue<std::uint64_t>(input) != config_.hiddenSize ||
        readValue<std::uint64_t>(input) != config_.replayCapacity) {
        throw std::runtime_error("DQN experience data is incompatible with this configuration");
    }
    const float epsilon = readValue<float>(input);
    if (!std::isfinite(epsilon) || epsilon < 0.0F || epsilon > 1.0F) {
        throw std::runtime_error("invalid exploration rate in DQN experience data");
    }
    const auto trainingSteps = readValue<std::uint64_t>(input);
    readVector(input, onlineInputWeights_);
    readVector(input, onlineInputBias_);
    readVector(input, onlineOutputWeights_);
    readVector(input, onlineOutputBias_);

    const auto count = readValue<std::uint64_t>(input);
    const auto next = readValue<std::uint64_t>(input);
    if (count > config_.replayCapacity || next >= config_.replayCapacity) {
        throw std::runtime_error("invalid replay buffer size in DQN experience data");
    }
    std::vector<Transition> entries;
    entries.reserve(static_cast<std::size_t>(count));
    for (std::uint64_t i = 0; i < count; ++i) {
        Transition transition;
        transition.state = readObservation(input);
        transition.action = readValue<ActionIndex>(input);
        transition.reward = readValue<float>(input);
        transition.nextState = readObservation(input);
        transition.done = readValue<std::uint8_t>(input) != 0;
        for (auto& valid : transition.nextMask) {
            valid = readValue<std::uint8_t>(input) != 0;
        }
        if (!std::isfinite(transition.reward)) {
            throw std::runtime_error("invalid reward in DQN experience data");
        }
        entries.push_back(transition);
    }
    replay_.restore(std::move(entries), static_cast<std::size_t>(next));
    epsilon_ = epsilon;
    trainingSteps_ = static_cast<std::size_t>(trainingSteps);
    copyTargetNetwork();
}

} // namespace worldbox::agent
