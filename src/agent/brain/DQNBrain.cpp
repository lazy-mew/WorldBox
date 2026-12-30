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

float factorizedNoise(std::mt19937& random) {
    std::normal_distribution<float> normal(0.0F, 1.0F);
    const float noise = normal(random);
    return std::copysign(std::sqrt(std::abs(noise)), noise);
}

} // namespace

DQNBrain::DQNBrain(AgentConfig config, std::uint32_t seed)
    : config_(std::move(config)),
      replay_(config_.replayCapacity, seed),
      random_(seed),
      onlineInputWeights_(config_.hiddenSize * ObservationSize),
      onlineInputBias_(config_.hiddenSize),
      onlineOutputWeights_(LearnedActionCount * config_.hiddenSize),
      onlineOutputBias_(LearnedActionCount, 0.0F),
      targetInputWeights_(config_.hiddenSize * ObservationSize),
      targetInputBias_(config_.hiddenSize),
      targetOutputWeights_(LearnedActionCount * config_.hiddenSize),
      targetOutputBias_(LearnedActionCount, 0.0F),
      onlineInputWeightSigma_(config_.hiddenSize * ObservationSize,
                              0.5F / std::sqrt(static_cast<float>(ObservationSize))),
      onlineInputBiasSigma_(config_.hiddenSize,
                            0.5F / std::sqrt(static_cast<float>(ObservationSize))),
      onlineOutputWeightSigma_(LearnedActionCount * config_.hiddenSize,
                               0.5F / std::sqrt(static_cast<float>(config_.hiddenSize))),
      onlineOutputBiasSigma_(LearnedActionCount,
                             0.5F / std::sqrt(static_cast<float>(config_.hiddenSize))) {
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

DQNBrain::NoisyNetwork DQNBrain::sampleNoisyNetwork(bool target) {
    const auto& inputWeights = target ? targetInputWeights_ : onlineInputWeights_;
    const auto& inputBias = target ? targetInputBias_ : onlineInputBias_;
    const auto& outputWeights = target ? targetOutputWeights_ : onlineOutputWeights_;
    const auto& outputBias = target ? targetOutputBias_ : onlineOutputBias_;
    const auto& inputWeightSigma = target ? targetInputWeightSigma_ : onlineInputWeightSigma_;
    const auto& inputBiasSigma = target ? targetInputBiasSigma_ : onlineInputBiasSigma_;
    const auto& outputWeightSigma = target ? targetOutputWeightSigma_ : onlineOutputWeightSigma_;
    const auto& outputBiasSigma = target ? targetOutputBiasSigma_ : onlineOutputBiasSigma_;

    NoisyNetwork noisy;
    noisy.inputWeights.resize(inputWeights.size());
    noisy.inputBias.resize(inputBias.size());
    noisy.outputWeights.resize(outputWeights.size());
    noisy.outputBias.resize(outputBias.size());
    noisy.inputWeightNoise.resize(inputWeights.size());
    noisy.inputBiasNoise.resize(inputBias.size());
    noisy.outputWeightNoise.resize(outputWeights.size());
    noisy.outputBiasNoise.resize(outputBias.size());

    std::vector<float> hiddenNoise(config_.hiddenSize);
    for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
        hiddenNoise[hidden] = factorizedNoise(random_);
        noisy.inputBiasNoise[hidden] = hiddenNoise[hidden];
        noisy.inputBias[hidden] =
            inputBias[hidden] + inputBiasSigma[hidden] * hiddenNoise[hidden];
    }
    std::vector<float> featureNoise(ObservationSize);
    for (std::size_t feature = 0; feature < ObservationSize; ++feature) {
        featureNoise[feature] = factorizedNoise(random_);
    }
    for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
        const auto offset = hidden * ObservationSize;
        for (std::size_t feature = 0; feature < ObservationSize; ++feature) {
            const float noise = hiddenNoise[hidden] * featureNoise[feature];
            noisy.inputWeightNoise[offset + feature] = noise;
            noisy.inputWeights[offset + feature] =
                inputWeights[offset + feature] + inputWeightSigma[offset + feature] * noise;
        }
    }

    std::vector<float> actionNoise(LearnedActionCount);
    for (std::size_t action = 0; action < LearnedActionCount; ++action) {
        actionNoise[action] = factorizedNoise(random_);
        noisy.outputBiasNoise[action] = actionNoise[action];
        noisy.outputBias[action] =
            outputBias[action] + outputBiasSigma[action] * actionNoise[action];
    }
    for (std::size_t action = 0; action < LearnedActionCount; ++action) {
        const auto offset = action * config_.hiddenSize;
        for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
            const float noise = actionNoise[action] * hiddenNoise[hidden];
            noisy.outputWeightNoise[offset + hidden] = noise;
            noisy.outputWeights[offset + hidden] =
                outputWeights[offset + hidden] + outputWeightSigma[offset + hidden] * noise;
        }
    }
    return noisy;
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
    const auto noisy = sampleNoisyNetwork(false);
    const auto values = forward(noisy.inputWeights, noisy.inputBias,
                                noisy.outputWeights, noisy.outputBias, observation).output;
    auto best = candidates.front();
    for (const auto action : candidates) {
        if (values[action] > values[best]) {
            best = action;
        }
    }
    return best;
}

void DQNBrain::remember(const Transition& transition) {
    recordNStep(transition);
}

void DQNBrain::recordNStep(const Transition& transition) {
    pendingTransitions_.push_back(transition);
    if (pendingTransitions_.size() >= NStepSize) {
        replayNStepSequence();
    } else if (transition.done) {
        replayNStepSequence();
    }
}

void DQNBrain::replayNStepSequence() {
    bool drainRemaining = false;
    while (!pendingTransitions_.empty()) {
        const bool terminalReached = pendingTransitions_.front().done;
        if (pendingTransitions_.size() < NStepSize &&
            !terminalReached && !drainRemaining) {
            break;
        }
        drainRemaining = drainRemaining || terminalReached;

        const std::size_t length =
            std::min(NStepSize, pendingTransitions_.size());
        Transition nStepTransition = pendingTransitions_.front();
        nStepTransition.reward = 0.0F;
        nStepTransition.done = false;

        float discount = 1.0F;
        std::size_t nextIndex = 0;
        for (; nextIndex < length; ++nextIndex) {
            const auto& step = pendingTransitions_[nextIndex];
            nStepTransition.reward += discount * step.reward;
            nStepTransition.done = step.done;
            if (step.done) {
                ++nextIndex;
                break;
            }
            discount *= config_.gamma;
        }

        if (nextIndex > 0 && nextIndex <= pendingTransitions_.size()) {
            if (nStepTransition.done) {
                nStepTransition.nextState =
                    pendingTransitions_[nextIndex - 1].nextState;
                nStepTransition.nextMask =
                    pendingTransitions_[nextIndex - 1].nextMask;
            } else {
                nStepTransition.nextState =
                    pendingTransitions_[length - 1].nextState;
                nStepTransition.nextMask =
                    pendingTransitions_[length - 1].nextMask;
            }
        }
        replay_.push(nStepTransition);
        pendingTransitions_.pop_front();
    }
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
    std::vector<float> gradInputWeightSigma(onlineInputWeightSigma_.size(), 0.0F);
    std::vector<float> gradInputBiasSigma(onlineInputBiasSigma_.size(), 0.0F);
    std::vector<float> gradOutputWeightSigma(onlineOutputWeightSigma_.size(), 0.0F);
    std::vector<float> gradOutputBiasSigma(onlineOutputBiasSigma_.size(), 0.0F);
    const auto onlineNoisy = sampleNoisyNetwork(false);
    const auto targetNoisy = sampleNoisyNetwork(true);

    for (const auto& transition : batch) {
        const auto current = forward(onlineNoisy.inputWeights, onlineNoisy.inputBias,
                                     onlineNoisy.outputWeights, onlineNoisy.outputBias,
                                     transition.state);
        float targetValue = transition.reward;
        if (!transition.done) {
            const auto future = forward(targetNoisy.inputWeights, targetNoisy.inputBias,
                                        targetNoisy.outputWeights, targetNoisy.outputBias,
                                        transition.nextState).output;
            float bestFuture = -std::numeric_limits<float>::infinity();
            for (std::size_t action = 0; action < LearnedActionCount; ++action) {
                if (transition.nextMask[action]) {
                    bestFuture = std::max(bestFuture, future[action]);
                }
            }
            if (std::isfinite(bestFuture)) {
                targetValue += std::pow(config_.gamma,
                                        static_cast<float>(NStepSize)) * bestFuture;
            }
        }
        const float error = current.output[transition.action] - targetValue;
        static constexpr float HuberDelta = 1.0F;
        const float outputGradient =
            (std::abs(error) <= HuberDelta ? error : std::copysign(HuberDelta, error)) /
            static_cast<float>(batch.size());
        const auto outputOffset = static_cast<std::size_t>(transition.action) * config_.hiddenSize;
        for (std::size_t hidden = 0; hidden < config_.hiddenSize; ++hidden) {
            gradOutputWeights[outputOffset + hidden] += outputGradient * current.hidden[hidden];
            gradOutputWeightSigma[outputOffset + hidden] +=
                outputGradient * current.hidden[hidden] *
                onlineNoisy.outputWeightNoise[outputOffset + hidden];
            const float hiddenGradient =
                outputGradient * onlineNoisy.outputWeights[outputOffset + hidden] *
                (current.preActivation[hidden] > 0.0F ? 1.0F : 0.0F);
            gradInputBias[hidden] += hiddenGradient;
            gradInputBiasSigma[hidden] +=
                hiddenGradient * onlineNoisy.inputBiasNoise[hidden];
            const auto inputOffset = hidden * ObservationSize;
            for (std::size_t feature = 0; feature < ObservationSize; ++feature) {
                gradInputWeights[inputOffset + feature] +=
                    hiddenGradient * transition.state.features[feature];
                gradInputWeightSigma[inputOffset + feature] +=
                    hiddenGradient * transition.state.features[feature] *
                    onlineNoisy.inputWeightNoise[inputOffset + feature];
            }
        }
        gradOutputBias[transition.action] += outputGradient;
        gradOutputBiasSigma[transition.action] +=
            outputGradient * onlineNoisy.outputBiasNoise[transition.action];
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
    applyGradient(onlineInputWeightSigma_, gradInputWeightSigma);
    applyGradient(onlineInputBiasSigma_, gradInputBiasSigma);
    applyGradient(onlineOutputWeightSigma_, gradOutputWeightSigma);
    applyGradient(onlineOutputBiasSigma_, gradOutputBiasSigma);
    for (auto& sigma : onlineInputWeightSigma_) {
        sigma = std::max(0.01F, sigma);
    }
    for (auto& sigma : onlineInputBiasSigma_) {
        sigma = std::max(0.01F, sigma);
    }
    for (auto& sigma : onlineOutputWeightSigma_) {
        sigma = std::max(0.01F, sigma);
    }
    for (auto& sigma : onlineOutputBiasSigma_) {
        sigma = std::max(0.01F, sigma);
    }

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
    targetInputWeightSigma_ = onlineInputWeightSigma_;
    targetInputBiasSigma_ = onlineInputBiasSigma_;
    targetOutputWeightSigma_ = onlineOutputWeightSigma_;
    targetOutputBiasSigma_ = onlineOutputBiasSigma_;
}

void DQNBrain::save(std::ostream& output) const {
    static constexpr char magic[] = "WBDQN003";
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
    writeVector(output, onlineInputWeightSigma_);
    writeVector(output, onlineInputBiasSigma_);
    writeVector(output, onlineOutputWeightSigma_);
    writeVector(output, onlineOutputBiasSigma_);

    writeValue(output, static_cast<std::uint64_t>(pendingTransitions_.size()));
    for (const auto& transition : pendingTransitions_) {
        writeObservation(output, transition.state);
        writeValue(output, transition.action);
        writeValue(output, transition.reward);
        writeObservation(output, transition.nextState);
        writeValue(output, static_cast<std::uint8_t>(transition.done ? 1 : 0));
        for (const auto valid : transition.nextMask) {
            writeValue(output, static_cast<std::uint8_t>(valid ? 1 : 0));
        }
    }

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
    if (!input) {
        throw std::runtime_error("invalid DQN experience data");
    }
    const std::string format(magic, sizeof(magic));
    if (format != "WBDQN002" && format != "WBDQN003") {
        throw std::runtime_error("invalid DQN experience data");
    }
    const bool noisyFormat = format == "WBDQN003";
    if (readValue<std::uint32_t>(input) != ObservationSize ||
        readValue<std::uint32_t>(input) != LearnedActionCount ||
        readValue<std::uint64_t>(input) != config_.hiddenSize ||
        readValue<std::uint64_t>(input) != config_.replayCapacity) {
        throw IncompatibleExperienceError("DQN experience data is incompatible with this configuration");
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
    if (noisyFormat) {
        readVector(input, onlineInputWeightSigma_);
        readVector(input, onlineInputBiasSigma_);
        readVector(input, onlineOutputWeightSigma_);
        readVector(input, onlineOutputBiasSigma_);

        const auto pendingCount = readValue<std::uint64_t>(input);
        if (pendingCount > NStepSize) {
            throw std::runtime_error("invalid pending N-step transition count");
        }
        pendingTransitions_.clear();
        for (std::uint64_t i = 0; i < pendingCount; ++i) {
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
                throw std::runtime_error("invalid pending reward in DQN experience data");
            }
            pendingTransitions_.push_back(transition);
        }
    }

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
    epsilon_ = 0.0F;
    trainingSteps_ = static_cast<std::size_t>(trainingSteps);
    copyTargetNetwork();
}

} // namespace worldbox::agent
