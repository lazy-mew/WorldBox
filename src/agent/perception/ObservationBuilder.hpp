#pragma once

#include "agent/core/AgentConfig.hpp"
#include "agent/perception/FeatureEncoder.hpp"
#include "agent/perception/Observation.hpp"
#include "agent/world/WorldState.hpp"

#include <algorithm>
#include <cmath>
#include <optional>

namespace worldbox::agent {

struct TaskObjective {
    bool hasPosition = false;
    int x = 0;
    int y = 0;
    std::uint32_t civilizationId = 0;
    float progress = 0.0F;
    bool complete = false;
};

class ObservationBuilder {
public:
    static constexpr float TargetRange = 32.0F;     // tầm nhìn hướng-tới-mục-tiêu (ô)
    static constexpr float TargetFarRange = 128.0F; // dùng cho thủ đô (xa hơn)

    static Observation build(const AgentSnapshot& agent,
                             const std::optional<CivilizationSnapshot>& ownCiv,
                             const std::optional<CivilizationSnapshot>& targetCiv,
                             const TaskObjective& objective,
                             std::size_t deaths,
                             const RelationSnapshot& relation = {}) {
        Observation result;
        auto& f = result.features;
        writeScalars(f, agent, ownCiv, targetCiv, objective, deaths);
        writeTargets(f, agent, ownCiv, targetCiv);
        writeEnvironment(f, agent);
        writeDiplomacy(f, ownCiv, targetCiv, relation);
        writeInternal(f, agent);
        writePatch(f, agent);
        return result;
    }

private:
    using Features = std::array<float, ObservationSize>;

    // ---- A. vô hướng cơ bản (giữ nguyên ý nghĩa cũ, chuẩn hoá vị trí theo kích thước bản đồ thật)
    static void writeScalars(Features& f, const AgentSnapshot& agent,
                             const std::optional<CivilizationSnapshot>& ownCiv,
                             const std::optional<CivilizationSnapshot>& targetCiv,
                             const TaskObjective& objective, std::size_t deaths) {
        const float mw = static_cast<float>(std::max(1, agent.mapWidth));
        const float mh = static_cast<float>(std::max(1, agent.mapHeight));
        f[0] = FeatureEncoder::normalized(agent.health, 0.0F, std::max(agent.maxHealth, 1.0F));
        f[1] = FeatureEncoder::signedNormalized(static_cast<float>(agent.x) - mw * 0.5F, mw * 0.5F);
        f[2] = FeatureEncoder::signedNormalized(static_cast<float>(agent.y) - mh * 0.5F, mh * 0.5F);
        f[3] = FeatureEncoder::normalized(ownCiv ? static_cast<float>(ownCiv->population) : 0.0F, 0.0F, 10000.0F);
        f[4] = FeatureEncoder::normalized(ownCiv ? ownCiv->militaryStrength : 0.0F, 0.0F, 10000.0F);
        f[5] = agent.isKing ? 1.0F : 0.0F;
        f[6] = FeatureEncoder::normalized(targetCiv ? static_cast<float>(targetCiv->population) : 0.0F, 0.0F, 10000.0F);
        f[7] = FeatureEncoder::normalized(targetCiv ? targetCiv->militaryStrength : 0.0F, 0.0F, 10000.0F);
        f[8] = targetCiv && agent.civilizationId == targetCiv->id ? 1.0F : 0.0F;
        f[9] = targetCiv && targetCiv->alive ? 1.0F : 0.0F;
        f[10] = FeatureEncoder::normalized(objective.progress, 0.0F, 1.0F);
        f[11] = objective.hasPosition
                    ? FeatureEncoder::signedNormalized(static_cast<float>(objective.x - agent.x), 256.0F) : 0.0F;
        f[12] = objective.hasPosition
                    ? FeatureEncoder::signedNormalized(static_cast<float>(objective.y - agent.y), 256.0F) : 0.0F;
        f[13] = agent.enemyNearby ? 1.0F : 0.0F;
        f[14] = agent.resourceNearby ? 1.0F : 0.0F;
        f[15] = agent.buildSiteNearby ? 1.0F : 0.0F;
        f[16] = agent.health <= agent.maxHealth * 0.25F ? 1.0F : 0.0F;
        f[17] = agent.alive ? 1.0F : 0.0F;
        const auto race = static_cast<std::size_t>(agent.race);
        if (race < 4) f[18 + race] = 1.0F;
        f[22] = agent.canGather ? 1.0F : 0.0F;
        f[23] = agent.canBuild ? 1.0F : 0.0F;
        f[24] = agent.canAttack ? 1.0F : 0.0F;
        f[25] = agent.canClaim ? 1.0F : 0.0F;
        f[26] = agent.canRecruit ? 1.0F : 0.0F;
        f[27] = agent.canDiplomacy ? 1.0F : 0.0F;
        f[28] = FeatureEncoder::normalized(static_cast<float>(agent.personalResources), 0.0F, 100.0F);
        f[29] = FeatureEncoder::normalized(static_cast<float>(deaths), 0.0F, 100.0F);
        f[30] = objective.complete ? 1.0F : 0.0F;
        f[31] = ownCiv ? 1.0F : 0.0F;
    }

    // ---- B. mỗi mục tiêu: (có?, dx, dy, khoảng cách) — dx,dy có dấu nên mạng biết hướng nào cần đi
    static void putTarget(Features& f, TargetKind kind, const AgentSnapshot& agent,
                          std::optional<int> tx, std::optional<int> ty, float range) {
        if (!tx || !ty) return;
        const std::size_t o = TargetOffset + static_cast<std::size_t>(kind) * 4;
        const float dx = static_cast<float>(*tx - agent.x);
        const float dy = static_cast<float>(*ty - agent.y);
        f[o] = 1.0F;
        f[o + 1] = FeatureEncoder::signedNormalized(dx, range);
        f[o + 2] = FeatureEncoder::signedNormalized(dy, range);
        f[o + 3] = FeatureEncoder::normalized(std::sqrt(dx * dx + dy * dy), 0.0F, range * 1.5F);
    }

    static void writeTargets(Features& f, const AgentSnapshot& a,
                             const std::optional<CivilizationSnapshot>& own,
                             const std::optional<CivilizationSnapshot>& target) {
        putTarget(f, TargetResource, a, a.nearestResourceX, a.nearestResourceY, TargetRange);
        putTarget(f, TargetEnemy, a, a.nearestEnemyX, a.nearestEnemyY, TargetRange);
        putTarget(f, TargetBuildSite, a, a.nearestBuildSiteX, a.nearestBuildSiteY, TargetRange);
        putTarget(f, TargetThreatAnimal, a, a.threatAnimalX, a.threatAnimalY, TargetRange);
        putTarget(f, TargetPreyAnimal, a, a.preyAnimalX, a.preyAnimalY, TargetRange);
        if (own && own->alive) putTarget(f, TargetOwnCapital, a, own->capitalX, own->capitalY, TargetFarRange);
        if (target && target->alive) putTarget(f, TargetEnemyCapital, a, target->capitalX, target->capitalY, TargetFarRange);
        putTarget(f, TargetHazard, a, a.hazardX, a.hazardY, TargetRange);
    }

    // ---- C. môi trường
    static void writeEnvironment(Features& f, const AgentSnapshot& a) {
        std::size_t o = EnvOffset;
        f[o++] = FeatureEncoder::normalized(static_cast<float>(a.threatAnimalCount), 0.0F, 8.0F);
        f[o++] = FeatureEncoder::normalized(static_cast<float>(a.preyAnimalCount), 0.0F, 8.0F);
        f[o++] = FeatureEncoder::normalized(static_cast<float>(a.alliesNearby), 0.0F, 16.0F);
        f[o++] = FeatureEncoder::normalized(static_cast<float>(a.enemiesNearby), 0.0F, 16.0F);
        f[o++] = FeatureEncoder::signedNormalized(a.currentX, 1.0F);
        f[o++] = FeatureEncoder::signedNormalized(a.currentY, 1.0F);
        f[o++] = FeatureEncoder::normalized(std::sqrt(a.currentX * a.currentX + a.currentY * a.currentY), 0.0F, 1.0F);
        f[o++] = FeatureEncoder::normalized(a.worldYear, 0.0F, 300.0F);
        const float angle = a.yearPhase * 6.2831853F;
        f[o++] = std::sin(angle);
        f[o++] = std::cos(angle);
        f[o++] = a.onOwnTerritory ? 1.0F : 0.0F;
        f[o++] = a.onForeignTerritory ? 1.0F : 0.0F;
        f[o++] = FeatureEncoder::signedNormalized(a.tileHeight - 20.0F, 80.0F);
        f[o++] = a.onFire ? 1.0F : 0.0F;
        f[o++] = a.nearWater ? 1.0F : 0.0F;
        float hazard = 0.0F;                       // mật độ nguy hiểm trong tầm nhìn
        if (a.hasPatch) for (const auto& c : a.patch) hazard += c.hazard > 0.0F ? 1.0F : 0.0F;
        f[o++] = hazard / static_cast<float>(PatchCells);
    }

    // ---- D. ngoại giao
    static void writeDiplomacy(Features& f, const std::optional<CivilizationSnapshot>& own,
                               const std::optional<CivilizationSnapshot>& target,
                               const RelationSnapshot& rel) {
        std::size_t o = DiplomacyOffset;
        f[o++] = rel.known ? 1.0F : 0.0F;
        f[o++] = FeatureEncoder::signedNormalized(rel.relation, 1.0F);
        f[o++] = rel.atWar ? 1.0F : 0.0F;
        f[o++] = rel.allied ? 1.0F : 0.0F;
        f[o++] = own ? FeatureEncoder::normalized(static_cast<float>(own->warCount), 0.0F, 8.0F) : 0.0F;
        f[o++] = own ? FeatureEncoder::normalized(static_cast<float>(own->allyCount), 0.0F, 8.0F) : 0.0F;
        f[o++] = own ? FeatureEncoder::normalized(own->stability, 0.0F, 100.0F) : 0.0F;
        f[o++] = own ? FeatureEncoder::normalized(own->food, 0.0F, 400.0F) : 0.0F;
        (void)target;
    }

    // ---- E. trạng thái nội tại
    static void writeInternal(Features& f, const AgentSnapshot& a) {
        std::size_t o = InternalOffset;
        if (a.stateCode < 8) f[o + a.stateCode] = 1.0F;
        o += 8;
        f[o++] = FeatureEncoder::signedNormalized(a.velocityX, 3.0F);
        f[o++] = FeatureEncoder::signedNormalized(a.velocityY, 3.0F);
        f[o++] = FeatureEncoder::normalized(a.age01, 0.0F, 1.0F);
        f[o++] = a.buffed ? 1.0F : 0.0F;
        f[o++] = a.roleCode == 1 ? 1.0F : 0.0F;
        f[o++] = a.roleCode == 2 ? 1.0F : 0.0F;
        f[o++] = a.busy ? 1.0F : 0.0F;
        f[o++] = a.health < a.maxHealth * 0.6F ? 1.0F : 0.0F;
    }

    // ---- F. lưới địa hình cục bộ
    static void writePatch(Features& f, const AgentSnapshot& a) {
        if (!a.hasPatch) return;
        for (int i = 0; i < PatchCells; ++i) {
            const PatchCell& c = a.patch[static_cast<std::size_t>(i)];
            const std::size_t o = PatchOffset + static_cast<std::size_t>(i) * PatchChannels;
            f[o + PatchBlocked] = c.blocked;
            f[o + PatchMoveCost] = c.moveCost;
            f[o + PatchElevation] = c.elevation;
            f[o + PatchResource] = c.resource;
            f[o + PatchOwnership] = c.ownership;
            f[o + PatchBuilding] = c.building;
            f[o + PatchHazard] = c.hazard;
            f[o + PatchExplored] = c.explored;
        }
    }
};

} // namespace worldbox::agent
