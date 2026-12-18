//Định nghĩa Race, BrainType, AgentStats, và struct AgentConfig chứa toàn bộ hyperparameter; 
//có fromJson<Json>() template để đọc config và validate() để kiểm tra tính hợp lệ.

#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>

namespace worldbox::agent {

enum class Race : std::uint8_t {
    Human,
    Elf,
    Orc,
    Dwarf
};

enum class BrainType : std::uint8_t {
    Dqn,
    Random
};

struct AgentStats {
    float maxHealth = 100.0F;
    float attack = 10.0F;
    float speed = 1.0F;
    float intelligence = 1.0F;
};

struct AgentConfig {
    BrainType brainType = BrainType::Dqn;
    float learningRate = 0.001F;
    float gamma = 0.97F;
    float epsilonStart = 1.0F;
    float epsilonMinimum = 0.05F;
    float epsilonDecay = 0.9995F;
    float rewardStepPenalty = 0.01F;
    float rewardProgressScale = 1.0F;
    float rewardCompletion = 10.0F;
    float rewardDeathPenalty = -2.0F;
    std::size_t replayCapacity = 20000;
    std::size_t batchSize = 64;
    std::size_t hiddenSize = 48;
    std::size_t trainEverySteps = 4;
    std::size_t targetUpdateInterval = 250;
    std::size_t respawnDelayTicks = 30;
    std::size_t saveEveryEpisodes = 1;
    std::uint32_t randomSeed = 0;
    std::filesystem::path experienceDirectory = "agent_experience";

    template <typename Json>
    static AgentConfig fromJson(const Json& json) {
        AgentConfig result;
        const auto brain = json.value("brain_type", std::string("dqn"));
        if (brain == "dqn") {
            result.brainType = BrainType::Dqn;
        } else if (brain == "random") {
            result.brainType = BrainType::Random;
        } else {
            throw std::invalid_argument("brain_type must be 'dqn' or 'random'");
        }
        result.learningRate = json.value("learning_rate", result.learningRate);
        result.gamma = json.value("gamma", result.gamma);
        result.epsilonStart = json.value("epsilon_start", result.epsilonStart);
        result.epsilonMinimum = json.value("epsilon_minimum", result.epsilonMinimum);
        result.epsilonDecay = json.value("epsilon_decay", result.epsilonDecay);
        result.rewardStepPenalty = json.value("reward_step_penalty", result.rewardStepPenalty);
        result.rewardProgressScale = json.value("reward_progress_scale", result.rewardProgressScale);
        result.rewardCompletion = json.value("reward_completion", result.rewardCompletion);
        result.rewardDeathPenalty = json.value("reward_death_penalty", result.rewardDeathPenalty);
        result.replayCapacity = json.value("replay_capacity", result.replayCapacity);
        result.batchSize = json.value("batch_size", result.batchSize);
        result.hiddenSize = json.value("hidden_size", result.hiddenSize);
        result.trainEverySteps = json.value("train_every_steps", result.trainEverySteps);
        result.targetUpdateInterval = json.value("target_update_interval", result.targetUpdateInterval);
        result.respawnDelayTicks = json.value("respawn_delay_ticks", result.respawnDelayTicks);
        result.saveEveryEpisodes = json.value("save_every_episodes", result.saveEveryEpisodes);
        result.randomSeed = json.value("random_seed", result.randomSeed);
        result.experienceDirectory = json.value(
            "experience_directory", result.experienceDirectory.string());
        result.validate();
        return result;
    }

    void validate() const {
        if ((brainType != BrainType::Dqn && brainType != BrainType::Random) ||
            !std::isfinite(learningRate) || learningRate <= 0.0F || learningRate > 1.0F ||
            !std::isfinite(gamma) || gamma < 0.0F || gamma > 1.0F ||
            !std::isfinite(epsilonStart) || epsilonStart < 0.0F || epsilonStart > 1.0F ||
            !std::isfinite(epsilonMinimum) || epsilonMinimum < 0.0F ||
            epsilonMinimum > epsilonStart ||
            !std::isfinite(epsilonDecay) || epsilonDecay <= 0.0F || epsilonDecay > 1.0F ||
            !std::isfinite(rewardStepPenalty) || rewardStepPenalty < 0.0F ||
            !std::isfinite(rewardProgressScale) ||
            !std::isfinite(rewardCompletion) ||
            !std::isfinite(rewardDeathPenalty) ||
            replayCapacity == 0 || batchSize == 0 || batchSize > replayCapacity ||
            hiddenSize == 0 || trainEverySteps == 0 || targetUpdateInterval == 0 ||
            saveEveryEpisodes == 0 || experienceDirectory.empty()) {
            throw std::invalid_argument("invalid agent configuration");
        }
    }
};

} // namespace worldbox::agent
