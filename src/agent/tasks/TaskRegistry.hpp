#pragma once

#include "agent/tasks/BecomeKingTask.hpp"
#include "agent/tasks/DestroyCivTask.hpp"
#include "agent/tasks/ExploreTask.hpp"
#include "agent/tasks/GatherResourcesTask.hpp"
#include "agent/tasks/SurviveTask.hpp"

#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace worldbox::agent {

class ITask;

class TaskRegistry {
public:
    static std::unique_ptr<ITask> create(const TaskSpec& spec) {
        if (spec.type == "become_king" && spec.targetCivilizationId != 0) {
            return std::make_unique<BecomeKingTask>(spec);
        }
        if (spec.type == "destroy_civilization" && spec.targetCivilizationId != 0) {
            return std::make_unique<DestroyCivTask>(spec);
        }
        if (spec.type == "explore_region" && spec.radius > 0) {
            return std::make_unique<ExploreTask>(spec);
        }
        if (spec.type == "survive" && spec.durationTicks > 0) {
            return std::make_unique<SurviveTask>(spec);
        }
        if (spec.type == "gather_resources" && spec.resourceGoal > 0) {
            return std::make_unique<GatherResourcesTask>(spec);
        }
        throw std::invalid_argument("unsupported or invalid agent task: " + spec.type);
    }

    static std::vector<TaskSpec> worldChallenges() {
        return {
            {"become_king", "Become king of a civilization"},
            {"destroy_civilization", "Destroy a rival civilization"},
            {"explore_region", "Explore a world location", 0, 0, 0, 4},
            {"survive", "Survive for a number of world ticks", 0, 0, 0, 0, 10000},
            {"gather_resources", "Gather a target amount of resources", 0, 0, 0, 4, 0, 100},
        };
    }
};

} // namespace worldbox::agent
