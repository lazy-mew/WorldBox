//DQN chỉ xuất ra một số nguyên 0..7 (action index), nhưng Action cần tọa độ, targetId, kind... ActionSpace làm 2 việc:
// Việc 1 : validActions() — mặt nạ hành động hợp lệ => Trả về mảng 8 bool: action nào hiện tại hợp lệ với agent này.
// Việc 2: toWorldAction() — dịch index → Action

#pragma once

#include "agent/action/Action.hpp"
#include "agent/perception/ObservationBuilder.hpp"
#include "agent/world/WorldState.hpp"

#include <array>
#include <stdexcept>

namespace worldbox::agent {

using ActionMask = std::array<bool, LearnedActionCount>;
using ActionIndex = std::uint8_t;

class ActionSpace {
public:
    static constexpr ActionIndex Wait = 0;
    static constexpr ActionIndex MoveToGoal = 1;
    static constexpr ActionIndex Gather = 2;
    static constexpr ActionIndex Build = 3;
    static constexpr ActionIndex Attack = 4;
    static constexpr ActionIndex Claim = 5;
    static constexpr ActionIndex Recruit = 6;
    static constexpr ActionIndex Diplomacy = 7;

    static ActionMask validActions(const AgentSnapshot& agent,
                                   const TaskObjective& objective) noexcept {
        if (agent.busy) {
            return {true, false, false, false, false, false, false, false};
        }
        return {true, objective.hasPosition,
                agent.canGather && agent.nearestResourceX && agent.nearestResourceY,
                agent.canBuild && agent.buildSiteNearby,
                agent.canAttack && agent.enemyNearby && agent.nearestEnemyId, agent.canClaim,
                agent.canRecruit, agent.canDiplomacy};
    }

    static Action toWorldAction(AgentId actor,
                                ActionIndex index,
                                const AgentSnapshot& agent,
                                const TaskObjective& objective) {
        Action action;
        action.actor = actor;
        switch (index) {
        case Wait:
            action.kind = ActionKind::Wait;
            break;
        case MoveToGoal:
            if (!objective.hasPosition) {
                throw std::invalid_argument("move action requires a task objective");
            }
            action.kind = ActionKind::MoveTo;
            action.targetX = objective.x;
            action.targetY = objective.y;
            action.targetId = objective.civilizationId;
            break;
        case Gather:
            if (!agent.canGather || !agent.nearestResourceX || !agent.nearestResourceY) {
                throw std::invalid_argument("gather action has no reachable resource");
            }
            action.kind = ActionKind::Gather;
            action.targetX = *agent.nearestResourceX;
            action.targetY = *agent.nearestResourceY;
            break;
        case Build:
            if (!agent.canBuild || !agent.buildSiteNearby) {
                throw std::invalid_argument("build action has no valid build site");
            }
            action.kind = ActionKind::Build;
            break;
        case Attack:
            if (!agent.canAttack || !agent.enemyNearby || !agent.nearestEnemyId) {
                throw std::invalid_argument("attack action has no valid enemy");
            }
            action.kind = ActionKind::Attack;
            action.targetId = *agent.nearestEnemyId;
            break;
        case Claim:
            if (!agent.canClaim) {
                throw std::invalid_argument("claim action is not currently valid");
            }
            action.kind = ActionKind::Claim;
            break;
        case Recruit:
            if (!agent.canRecruit) {
                throw std::invalid_argument("recruit action is not currently valid");
            }
            action.kind = ActionKind::Recruit;
            break;
        case Diplomacy:
            if (!agent.canDiplomacy) {
                throw std::invalid_argument("diplomacy action is not currently valid");
            }
            action.kind = ActionKind::Diplomacy;
            break;
        default:
            throw std::out_of_range("invalid learned action index");
        }
        return action;
    }
};

} // namespace worldbox::agent
