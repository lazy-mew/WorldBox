#pragma once

#include "agent/core/AgentConfig.hpp"
#include "agent/core/AgentId.hpp"
#include "agent/perception/Observation.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace worldbox::agent {

// Một ô của lưới địa hình quanh agent (đã chuẩn hoá, xem PatchChannel).
struct PatchCell {
    float blocked = 0.0F;
    float moveCost = 0.0F;
    float elevation = 0.0F;
    float resource = 0.0F;
    float ownership = 0.0F;
    float building = 0.0F;
    float hazard = 0.0F;
    float explored = 0.0F;
};

struct AgentSnapshot {
    AgentId id = InvalidAgentId;
    bool alive = false;
    Race race = Race::Human;
    int x = 0;
    int y = 0;
    float health = 0.0F;
    float maxHealth = 1.0F;
    std::uint32_t civilizationId = 0;
    bool isKing = false;
    bool canGather = false;
    bool canBuild = false;
    bool canAttack = false;
    bool canClaim = false;
    bool canRecruit = false;
    bool canDiplomacy = false;
    bool busy = false;
    bool enemyNearby = false;
    bool resourceNearby = false;
    bool buildSiteNearby = false;
    std::optional<int> nearestResourceX;
    std::optional<int> nearestResourceY;
    std::optional<AgentId> nearestEnemyId;
    std::optional<int> nearestEnemyX;
    std::optional<int> nearestEnemyY;
    std::uint32_t personalResources = 0;

    // ---- bản đồ & thời gian
    int mapWidth = 256;
    int mapHeight = 256;
    float worldYear = 0.0F;
    float yearPhase = 0.0F;            // 0..1 trong năm

    // ---- mục tiêu gần nhất
    std::optional<int> nearestBuildSiteX;
    std::optional<int> nearestBuildSiteY;
    std::optional<int> threatAnimalX;  // thú săn mồi (nguy hiểm)
    std::optional<int> threatAnimalY;
    std::optional<int> preyAnimalX;    // thú hiền có thể săn
    std::optional<int> preyAnimalY;
    std::optional<int> hazardX;        // lửa / bão / thiên thạch gần nhất
    std::optional<int> hazardY;
    int threatAnimalCount = 0;
    int preyAnimalCount = 0;
    int alliesNearby = 0;
    int enemiesNearby = 0;

    // ---- môi trường dưới chân
    float tileHeight = 0.0F;           // độ cao thô (-20..100)
    bool onOwnTerritory = false;
    bool onForeignTerritory = false;
    bool onFire = false;
    bool nearWater = false;
    float currentX = 0.0F;             // hải lưu gần đó, độ lớn 0..1
    float currentY = 0.0F;

    // ---- trạng thái nội tại
    std::uint8_t stateCode = 0;        // 0..7 (FSM của dân)
    std::uint8_t roleCode = 0;         // 0 thợ, 1 lính, 2 học giả
    float velocityX = 0.0F;            // ô/lần cập nhật
    float velocityY = 0.0F;
    float age01 = 0.0F;                // tuổi / tuổi thọ
    bool buffed = false;

    // ---- lưới địa hình 7x7
    bool hasPatch = false;
    std::array<PatchCell, PatchCells> patch{};
};

struct CivilizationSnapshot {
    std::uint32_t id = 0;
    bool alive = false;
    std::uint32_t population = 0;
    std::uint32_t leaderId = 0;
    float militaryStrength = 0.0F;
    int capitalX = 0;
    int capitalY = 0;
    int warCount = 0;                  // số nước đang giao chiến
    int allyCount = 0;                 // số đồng minh
    float stability = 0.0F;            // 0..100
    float food = 0.0F;
};

// Quan hệ giữa hai vương quốc (a -> b).
struct RelationSnapshot {
    bool known = false;
    float relation = 0.0F;             // -1 (thù địch) .. 1 (đồng minh)
    bool atWar = false;
    bool allied = false;
};

class WorldState {
public:
    virtual ~WorldState() = default;
    virtual std::optional<AgentSnapshot> agent(AgentId id) const = 0;
    virtual std::optional<CivilizationSnapshot> civilization(std::uint32_t id) const = 0;
    virtual bool isExplored(int x, int y) const = 0;
    // Mặc định rỗng để các WorldState đơn giản (kiểm thử) không phải cài đặt.
    virtual RelationSnapshot relation(std::uint32_t /*from*/, std::uint32_t /*to*/) const { return {}; }
};

} // namespace worldbox::agent
