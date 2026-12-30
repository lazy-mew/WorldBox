#include "systems/AgentIntegration.hpp"

#include "agent/action/Action.hpp"
#include "agent/spawning/AgentSpawner.hpp"
#include "agent/perception/ObservationBuilder.hpp"
#include "agent/world/WorldState.hpp"
#include "core/AnimalDefs.hpp"
#include "systems/AgentAI.hpp"
#include "systems/Sim.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

namespace wb {
namespace {

using worldbox::agent::Action;
using worldbox::agent::ActionKind;
using worldbox::agent::AgentId;
using worldbox::agent::AgentSnapshot;
using worldbox::agent::CivilizationSnapshot;
using worldbox::agent::WorldState;
using worldbox::agent::PatchCell;
using worldbox::agent::RelationSnapshot;
using LastPositions = std::unordered_map<worldbox::agent::AgentId, std::pair<float, float>>;

std::uint64_t tileKey(const Sim& sim, int x, int y) {
    return static_cast<std::uint64_t>(y) * static_cast<std::uint64_t>(sim.map.w) +
           static_cast<std::uint64_t>(x);
}

bool validRace(int race) {
    return race >= 0 && race < RACE_COUNT;
}

bool validLandTile(const Sim& sim, int x, int y) {
    return sim.map.in(x, y) &&
           tileCost(sim.map.at(x, y), PM_LAND) > 0 &&
           sim.map.bldAt[sim.map.idx(x, y)] < 0 &&
           sim.map.fire[sim.map.idx(x, y)] == 0;
}

int findSpawnTile(const Sim& sim, const Civ& civ) {
    if (civ.capital < 0 || civ.capital >= sim.map.count() ||
        sim.map.w <= 0 || sim.map.h <= 0) {
        return -1;
    }
    const int cx = civ.capital % sim.map.w;
    const int cy = civ.capital / sim.map.w;
    int best = -1;
    int bestDistance = std::numeric_limits<int>::max();
    for (int y = 0; y < sim.map.h; ++y) {
        for (int x = 0; x < sim.map.w; ++x) {
            const int tile = sim.map.idx(x, y);
            if (sim.map.tiles[tile].ownerCivId != civ.id || !validLandTile(sim, x, y)) continue;
            const int dx = x - cx;
            const int dy = y - cy;
            const int distance = dx * dx + dy * dy;
            if (distance > 0 && distance < bestDistance) {
                best = tile;
                bestDistance = distance;
            }
        }
    }
    return best;
}

int findExploreTarget(const Sim& sim, int startTile) {
    const int sx = startTile % sim.map.w;
    const int sy = startTile / sim.map.w;
    constexpr int desiredDistanceSquared = 18 * 18;
    int best = -1;
    int bestScore = std::numeric_limits<int>::max();
    for (int y = 0; y < sim.map.h; ++y) {
        for (int x = 0; x < sim.map.w; ++x) {
            if (!validLandTile(sim, x, y)) continue;
            const int dx = x - sx;
            const int dy = y - sy;
            const int distanceSquared = dx * dx + dy * dy;
            if (distanceSquared < 8 * 8) continue;
            const int score = std::abs(distanceSquared - desiredDistanceSquared);
            if (score < bestScore) {
                best = sim.map.idx(x, y);
                bestScore = score;
            }
        }
    }
    return best;
}

int findControllerIndex(const Sim& sim, AgentId id) {
    for (std::size_t i = 0; i < sim.ag.controllerId.size(); ++i) {
        if (sim.ag.controllerId[i] == id) return static_cast<int>(i);
    }
    return -1;
}

bool routeTo(Sim& sim, int agentIndex, int goalTile) {
    auto& agent = sim.ag;
    if (goalTile < 0 || goalTile >= sim.map.count()) return false;
    if (agent.goal[agentIndex] == goalTile &&
        (!agent.path[agentIndex].empty() ||
         (agent.flags[agentIndex] & F_NEEDPATH) ||
         sim.tileOf(agent.x[agentIndex], agent.y[agentIndex]) == goalTile)) {
        return true;
    }

    agent.goal[agentIndex] = goalTile;
    agent.path[agentIndex].clear();
    if (sim.paths.budget <= 0) {
        agent.flags[agentIndex] |= F_NEEDPATH;
        return true;
    }
    agent.flags[agentIndex] &= static_cast<std::uint8_t>(~F_NEEDPATH);

    const int startTile = sim.tileOf(agent.x[agentIndex], agent.y[agentIndex]);
    const float intelligence = sim.cfg.races[agent.race[agentIndex]].intel;
    const float heuristicWeight = 1.0F + (1.0F - intelligence) * 1.8F;
    const int nodeLimit = 300 + static_cast<int>(intelligence * 3500.0F);
    const bool found = sim.paths.astar(
        sim.map, startTile, goalTile, PM_LAND, heuristicWeight, nodeLimit,
        agent.path[agentIndex]);
    if (!found && agent.path[agentIndex].empty() && startTile != goalTile) {
        agent.goal[agentIndex] = -1;
        return false;
    }

    return true;
}

class SimWorldState final : public WorldState {
public:
    SimWorldState(const Sim& sim, const std::vector<std::uint8_t>& explored, const LastPositions& last)
        : sim_(sim), explored_(explored), last_(last) {}

    std::optional<AgentSnapshot> agent(AgentId id) const override {
        const int index = findControllerIndex(sim_, id);
        if (index < 0) return std::nullopt;

        const auto& a = sim_.ag;
        AgentSnapshot result;
        result.id = id;
        result.alive = (a.flags[index] & F_DEAD) == 0;
        result.race = static_cast<worldbox::agent::Race>(a.race[index]);
        result.x = static_cast<int>(a.x[index]);
        result.y = static_cast<int>(a.y[index]);
        result.health = a.hp[index];
        result.maxHealth = sim_.cfg.races[a.race[index]].hp;
        result.civilizationId = a.civ[index];
        result.busy = a.state[index] == S_GATHER ||
                      a.state[index] == S_RETURN ||
                      a.state[index] == S_BUILD;
        result.personalResources = static_cast<std::uint32_t>(
            std::max(0.0F, a.carry[index]));

        fillEnvironment(index, result);

        const Civ* civ = sim_.civ(a.civ[index]);
        if (civ == nullptr || !civ->alive) return result;

        findNearbyResource(result);
        findNearbyBuildSite(result);
        findNearbyEnemy(index, result);
        return result;
    }

    std::optional<CivilizationSnapshot> civilization(std::uint32_t id) const override {
        const Civ* civ = sim_.civ(static_cast<int>(id));
        if (civ == nullptr) return std::nullopt;

        CivilizationSnapshot result;
        result.id = civ->id;
        result.alive = civ->alive;
        result.population = static_cast<std::uint32_t>(std::max(0, civ->pop));
        result.militaryStrength = static_cast<float>(std::max(0, civ->soldiers));
        result.stability = civ->stability;
        result.food = civ->food;
        for (const Civ& other : sim_.civs) {
            if (!other.alive || other.id == civ->id) continue;
            result.warCount += sim_.war[civ->id][other.id] ? 1 : 0;
            result.allyCount += sim_.rel[civ->id][other.id] >= 60 && !sim_.war[civ->id][other.id] ? 1 : 0;
        }
        if (civ->capital >= 0) {
            result.capitalX = civ->capital % sim_.map.w;
            result.capitalY = civ->capital / sim_.map.w;
        }
        return result;
    }

    bool isExplored(int x, int y) const override {
        if (!sim_.map.in(x, y)) return false;
        return explored_[static_cast<std::size_t>(tileKey(sim_, x, y))] != 0;
    }

    RelationSnapshot relation(std::uint32_t from, std::uint32_t to) const override {
        RelationSnapshot r;
        const Civ* a = sim_.civ(static_cast<int>(from));
        const Civ* b = sim_.civ(static_cast<int>(to));
        if (!a || !b || !a->alive || !b->alive || from == to) return r;
        r.known = true;
        r.relation = std::clamp(sim_.rel[from][to] / 100.0F, -1.0F, 1.0F);
        r.atWar = sim_.war[from][to] != 0;
        r.allied = !r.atWar && sim_.rel[from][to] >= 60;
        return r;
    }

private:
    // Cảm biến môi trường: thời gian, thú, thiên tai, hải lưu, trạng thái nội tại và lưới địa hình quanh agent.
    float ownership(int ownerCiv, int myCiv) const {
        if (ownerCiv == 0) return 0.0F;
        if (ownerCiv == myCiv) return 1.0F;
        if (myCiv > 0 && sim_.war[myCiv][ownerCiv]) return -1.0F;
        if (myCiv > 0 && sim_.rel[myCiv][ownerCiv] >= 60) return 0.5F;
        return -0.5F;
    }

    void fillEnvironment(int index, AgentSnapshot& r) const {
        const auto& a = sim_.ag;
        const int myCiv = a.civ[index];
        const float px = a.x[index], py = a.y[index];
        r.mapWidth = sim_.map.w;
        r.mapHeight = sim_.map.h;
        r.worldYear = static_cast<float>(sim_.year());
        r.yearPhase = static_cast<float>(std::fmod(sim_.time, sim_.cfg.yearSeconds) / sim_.cfg.yearSeconds);
        r.stateCode = a.state[index];
        r.roleCode = a.role[index];
        r.age01 = a.age[index] / std::max(1.0F, sim_.cfg.races[a.race[index]].lifespan);
        r.buffed = a.buff[index] > 0.0F;
        const auto last = last_.find(r.id);
        if (last != last_.end()) {
            r.velocityX = px - last->second.first;
            r.velocityY = py - last->second.second;
        }

        const int tile = sim_.tileOf(px, py);
        const int owner = sim_.map.tiles[tile].ownerCivId;
        r.tileHeight = sim_.map.tiles[tile].height;
        r.onOwnTerritory = owner != 0 && owner == myCiv;
        r.onForeignTerritory = owner != 0 && owner != myCiv;
        r.onFire = sim_.map.fire[tile] != 0;

        // ---- động vật: thú săn mồi (nguy hiểm) và con mồi
        float threatD = 1e9F, preyD = 1e9F;
        for (const Animal& an : sim_.animals) {
            const float dx = an.x - px, dy = an.y - py, d = dx * dx + dy * dy;
            if (d > 144.0F) continue;
            const wb::AnimalDef& def = wb::animalDef(an.kind);
            if (def.habitat == wb::Habitat::Water || def.domestic) continue;
            if (def.diet == wb::Diet::Carnivore && d <= 100.0F) {
                r.threatAnimalCount++;
                if (d < threatD) { threatD = d; r.threatAnimalX = static_cast<int>(an.x); r.threatAnimalY = static_cast<int>(an.y); }
            } else if (def.diet == wb::Diet::Herbivore) {
                r.preyAnimalCount++;
                if (d < preyD) { preyD = d; r.preyAnimalX = static_cast<int>(an.x); r.preyAnimalY = static_cast<int>(an.y); }
            }
        }

        // ---- người xung quanh: đồng minh / kẻ thù
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (static_cast<int>(i) == index || (a.flags[i] & F_DEAD)) continue;
            const float dx = a.x[i] - px, dy = a.y[i] - py;
            if (dx * dx + dy * dy > 144.0F) continue;
            const int other = a.civ[i];
            if (other == 0) continue;
            if (other == myCiv || (myCiv > 0 && sim_.rel[myCiv][other] >= 60)) r.alliesNearby++;
            else if (myCiv > 0 && sim_.war[myCiv][other]) r.enemiesNearby++;
        }

        // ---- thiên tai: lửa, bão, thiên thạch gần nhất
        float hazardD = 1e9F;
        auto considerHazard = [&](float hx, float hy) {
            const float d = (hx - px) * (hx - px) + (hy - py) * (hy - py);
            if (d < hazardD) { hazardD = d; r.hazardX = static_cast<int>(hx); r.hazardY = static_cast<int>(hy); }
        };
        const int cx = static_cast<int>(px), cy = static_cast<int>(py);
        for (int y = std::max(0, cy - 8); y <= std::min(sim_.map.h - 1, cy + 8); ++y)
            for (int x = std::max(0, cx - 8); x <= std::min(sim_.map.w - 1, cx + 8); ++x)
                if (sim_.map.fire[sim_.map.idx(x, y)]) considerHazard(x + 0.5F, y + 0.5F);
        for (const Storm& st : sim_.storms) {
            const float d = std::sqrt((st.x - px) * (st.x - px) + (st.y - py) * (st.y - py));
            if (d < st.r + 8.0F) considerHazard(st.x, st.y);
        }
        for (const Meteor& m : sim_.meteors) {
            const float d = std::sqrt((m.x - px) * (m.x - px) + (m.y - py) * (m.y - py));
            if (d < 12.0F) considerHazard(m.x, m.y);
        }

        // ---- lưới địa hình 7x7 (bước 2 ô)
        constexpr int radius = worldbox::agent::PatchRadius;
        constexpr int stride = worldbox::agent::PatchStride;
        const float hereHeight = r.tileHeight;
        int cell = 0;
        for (int gy = -radius; gy <= radius; ++gy) {
            for (int gx = -radius; gx <= radius; ++gx, ++cell) {
                PatchCell& pc = r.patch[static_cast<std::size_t>(cell)];
                const int x = cx + gx * stride, y = cy + gy * stride;
                if (!sim_.map.in(x, y)) { pc.blocked = 1.0F; continue; }
                const int t = sim_.map.idx(x, y);
                const Tile& tl = sim_.map.tiles[t];
                const float cost = tileCost(tl, PM_LAND);
                pc.blocked = cost <= 0.0F ? 1.0F : 0.0F;
                pc.moveCost = cost <= 0.0F ? 1.0F : std::clamp(cost / 4.0F, 0.0F, 1.0F);
                pc.elevation = std::clamp((tl.height - hereHeight) / 40.0F, -1.0F, 1.0F);
                pc.resource = (tl.resource != R_NONE && !sim_.map.fire[t]) ? 1.0F : 0.0F;
                pc.ownership = ownership(tl.ownerCivId, myCiv);
                const int bi = sim_.map.bldAt[t];
                if (bi >= 0 && sim_.blds[bi].alive) pc.building = sim_.blds[bi].civ == myCiv ? 1.0F : 0.5F;
                pc.hazard = sim_.map.fire[t] ? 1.0F : 0.0F;
                pc.explored = explored_[static_cast<std::size_t>(tileKey(sim_, x, y))] ? 1.0F : 0.0F;
                if (tl.height < 0) r.nearWater = true;
            }
        }
        for (const Storm& st : sim_.storms)
            for (int i = 0; i < worldbox::agent::PatchCells; ++i) {
                const int gx = i % worldbox::agent::PatchSide - radius, gy = i / worldbox::agent::PatchSide - radius;
                const float x = cx + gx * stride, y = cy + gy * stride;
                if ((x - st.x) * (x - st.x) + (y - st.y) * (y - st.y) < st.r * st.r)
                    r.patch[static_cast<std::size_t>(i)].hazard = std::max(r.patch[static_cast<std::size_t>(i)].hazard, 0.6F);
            }
        for (const Meteor& m : sim_.meteors)
            for (int i = 0; i < worldbox::agent::PatchCells; ++i) {
                const int gx = i % worldbox::agent::PatchSide - radius, gy = i / worldbox::agent::PatchSide - radius;
                const float x = cx + gx * stride, y = cy + gy * stride;
                if ((x - m.x) * (x - m.x) + (y - m.y) * (y - m.y) < 9.0F)
                    r.patch[static_cast<std::size_t>(i)].hazard = std::max(r.patch[static_cast<std::size_t>(i)].hazard, 0.8F);
            }
        r.hasPatch = true;

        // hải lưu chỉ có ý nghĩa khi gần biển
        if (r.nearWater) {
            const wb::Flow f = sim_.currents.flow(px, py, sim_.time);
            r.currentX = f.x; r.currentY = f.y;
        }
    }

    void findNearbyResource(AgentSnapshot& result) const {
        constexpr int radius = 20;
        int bestDistance = radius * radius + 1;
        for (int y = std::max(0, result.y - radius);
             y <= std::min(sim_.map.h - 1, result.y + radius); ++y) {
            for (int x = std::max(0, result.x - radius);
                 x <= std::min(sim_.map.w - 1, result.x + radius); ++x) {
                const int dx = x - result.x;
                const int dy = y - result.y;
                const int distance = dx * dx + dy * dy;
                if (distance >= bestDistance) continue;
                const int tile = sim_.map.idx(x, y);
                const auto& cell = sim_.map.tiles[tile];
                if (cell.resource == R_NONE ||
                    (cell.ownerCivId != 0 &&
                     cell.ownerCivId != result.civilizationId) ||
                    sim_.map.fire[tile] || tileCost(cell, PM_LAND) <= 0) {
                    continue;
                }
                result.nearestResourceX = x;
                result.nearestResourceY = y;
                bestDistance = distance;
            }
        }
        result.resourceNearby = result.nearestResourceX.has_value();
        result.canGather = result.resourceNearby;
    }

    void findNearbyBuildSite(AgentSnapshot& result) const {
        constexpr int radius = 24;
        int bestDistance = radius * radius + 1;
        for (const Building& building : sim_.blds) {
            if (!building.alive || building.done ||
                building.civ != result.civilizationId) {
                continue;
            }
            const int x = building.tile % sim_.map.w;
            const int y = building.tile / sim_.map.w;
            const int dx = x - result.x;
            const int dy = y - result.y;
            const int distance = dx * dx + dy * dy;
            if (distance < bestDistance) bestDistance = distance;
        }
        result.buildSiteNearby = bestDistance <= radius * radius;
        result.canBuild = result.buildSiteNearby;
    }

    void findNearbyEnemy(int index, AgentSnapshot& result) const {
        constexpr int radius = 12;
        const auto& a = sim_.ag;
        int bestDistance = radius * radius + 1;
        for (std::size_t i = 0; i < a.size(); ++i) {
            const int civId = a.civ[i];
            if (static_cast<int>(i) == index || (a.flags[i] & F_DEAD) ||
                civId == 0 || civId == result.civilizationId ||
                !sim_.war[result.civilizationId][civId]) {
                continue;
            }
            const int dx = static_cast<int>(a.x[i]) - result.x;
            const int dy = static_cast<int>(a.y[i]) - result.y;
            const int distance = dx * dx + dy * dy;
            if (distance >= bestDistance) continue;
            bestDistance = distance;
            result.nearestEnemyId = static_cast<AgentId>(i + 1);
            result.nearestEnemyX = static_cast<int>(a.x[i]);
            result.nearestEnemyY = static_cast<int>(a.y[i]);
        }
        result.enemyNearby = result.nearestEnemyId.has_value();
        result.canAttack = result.enemyNearby;
    }

    const Sim& sim_;
    const std::vector<std::uint8_t>& explored_;
    const LastPositions& last_;
};

void rejectAction(Sim& sim, const Action& action, const char* reason) {
    sim.log(0, "Agent %u: lệnh bị từ chối (%s)",
            static_cast<unsigned>(action.actor), reason);
}

void applyAction(Sim& sim, const Action& action) {
    if (action.kind == ActionKind::Spawn) {
        if (findControllerIndex(sim, action.actor) >= 0) return;
        const int race = static_cast<int>(action.race);
        if (!validRace(race) || !sim.map.in(action.targetX, action.targetY) ||
            !validLandTile(sim, action.targetX, action.targetY)) {
            rejectAction(sim, action, "vị trí hoặc chủng tộc không hợp lệ");
            return;
        }
        const auto& raceDef = sim.cfg.races[race];
        const auto close = [](float left, float right) {
            return std::abs(left - right) <= 0.001F;
        };
        if (!close(action.stats.maxHealth, raceDef.hp) ||
            !close(action.stats.attack, raceDef.attack) ||
            !close(action.stats.speed, raceDef.speed) ||
            !close(action.stats.intelligence, raceDef.intel)) {
            rejectAction(sim, action, "chỉ số spawn phải theo cấu hình race của world");
            return;
        }

        const int tile = sim.map.idx(action.targetX, action.targetY);
        const int civId = sim.map.tiles[tile].ownerCivId;
        const int index = agentsys::spawn(
            sim, race, action.targetX + 0.5F, action.targetY + 0.5F,
            civId, 16.0F);
        sim.ag.controllerId[index] = action.actor;
        sim.ag.flags[index] |= F_RL_CONTROLLED;
        sim.ag.customName[index] = action.name.empty() ? "Agent" : action.name;
        return;
    }

    const int index = findControllerIndex(sim, action.actor);
    if (index < 0 || (sim.ag.flags[index] & F_DEAD)) {
        rejectAction(sim, action, "không tìm thấy cư dân còn sống");
        return;
    }

    auto& a = sim.ag;
    switch (action.kind) {
    case ActionKind::Wait:
        if (a.state[index] == S_GATHER || a.state[index] == S_RETURN ||
            a.state[index] == S_BUILD) {
            break;
        }
        a.path[index].clear();
        a.goal[index] = -1;
        a.target[index] = -1;
        a.flags[index] &= static_cast<std::uint8_t>(~F_NEEDPATH);
        a.state[index] = S_IDLE;
        break;

    case ActionKind::MoveTo: {
        if (!sim.map.in(action.targetX, action.targetY) ||
            tileCost(sim.map.at(action.targetX, action.targetY), PM_LAND) <= 0) {
            rejectAction(sim, action, "đích di chuyển không thể đi qua");
            return;
        }
        const int goal = sim.map.idx(action.targetX, action.targetY);
        if (!routeTo(sim, index, goal)) {
            rejectAction(sim, action, "không tìm được đường đi");
            return;
        }
        a.state[index] = S_IDLE;
        a.target[index] = -1;
        break;
    }

    case ActionKind::Gather: {
        if (!sim.map.in(action.targetX, action.targetY) || a.civ[index] == 0) {
            rejectAction(sim, action, "cư dân chưa thuộc nền văn minh hoặc tọa độ sai");
            return;
        }
        const int tile = sim.map.idx(action.targetX, action.targetY);
        const auto& cell = sim.map.tiles[tile];
        if (cell.resource == R_NONE ||
            (cell.ownerCivId != 0 && cell.ownerCivId != a.civ[index]) ||
            sim.map.fire[tile] ||
            tileCost(cell, PM_LAND) <= 0 || !routeTo(sim, index, tile)) {
            rejectAction(sim, action, "tài nguyên không hợp lệ hoặc không tới được");
            return;
        }
        const bool continuingGather =
            a.state[index] == S_GATHER && a.target[index] == tile;
        a.target[index] = tile;
        a.carryRes[index] = cell.resource;
        if (!continuingGather) a.work[index] = 1.5F;
        a.state[index] = S_GATHER;
        if (!continuingGather) a.think[index] = 0.0F;
        break;
    }

    case ActionKind::Build: {
        int best = -1;
        int bestDistance = std::numeric_limits<int>::max();
        for (std::size_t i = 0; i < sim.blds.size(); ++i) {
            const Building& building = sim.blds[i];
            if (!building.alive || building.done || building.civ != a.civ[index]) continue;
            const int dx = building.tile % sim.map.w - static_cast<int>(a.x[index]);
            const int dy = building.tile / sim.map.w - static_cast<int>(a.y[index]);
            const int distance = dx * dx + dy * dy;
            if (distance < bestDistance) {
                best = static_cast<int>(i);
                bestDistance = distance;
            }
        }
        if (best < 0 || !routeTo(sim, index, sim.blds[best].tile)) {
            rejectAction(sim, action, "không có công trình đang xây tới được");
            return;
        }
        if (a.state[index] != S_BUILD || a.target[index] != best) {
            ++sim.blds[best].workers;
        }
        a.target[index] = best;
        a.state[index] = S_BUILD;
        a.think[index] = 0.0F;
        break;
    }

    case ActionKind::Attack: {
        if (action.targetId == 0 ||
            action.targetId - 1 >= sim.ag.size()) {
            rejectAction(sim, action, "mục tiêu tấn công không tồn tại");
            return;
        }
        const int target = static_cast<int>(action.targetId - 1);
        if (a.civ[index] == 0 || a.civ[target] == 0 ||
            (a.flags[target] & F_DEAD) ||
            !sim.war[a.civ[index]][a.civ[target]]) {
            rejectAction(sim, action, "mục tiêu không phải kẻ địch đang giao chiến");
            return;
        }
        a.target[index] = target;
        a.state[index] = S_FIGHT;
        break;
    }

    case ActionKind::Claim:
    case ActionKind::Recruit:
    case ActionKind::Diplomacy:
        rejectAction(sim, action, "hành động này chưa có handler phía world");
        break;

    case ActionKind::Spawn:
        break;
    }
}

} // namespace

AgentIntegration::AgentIntegration(std::filesystem::path experienceDirectory) {
    config_.experienceDirectory = std::move(experienceDirectory);
    agents_ = std::make_unique<worldbox::agent::AgentSystem>(config_);
}

worldbox::agent::AgentId AgentIntegration::spawnExplorer(const Sim& sim, int race) {
    if (!validRace(race)) throw std::invalid_argument("race không hợp lệ");
    if (sim.map.w <= 0 || sim.map.h <= 0) {
        throw std::runtime_error("thế giới chưa được khởi tạo");
    }
    const Civ* selectedCiv = nullptr;
    for (const Civ& civ : sim.civs) {
        if (civ.alive && civ.race == race && civ.capital >= 0) {
            selectedCiv = &civ;
            break;
        }
    }
    if (selectedCiv == nullptr) {
        throw std::runtime_error("chưa có nền văn minh cùng chủng tộc");
    }

    const int startTile = findSpawnTile(sim, *selectedCiv);
    if (startTile < 0) throw std::runtime_error("không tìm thấy ô spawn hợp lệ");
    const int targetTile = findExploreTarget(sim, startTile);
    if (targetTile < 0) throw std::runtime_error("không tìm thấy vùng đất để khám phá");

    const auto& raceDef = sim.cfg.races[race];
    worldbox::agent::SpawnRequest request;
    request.x = startTile % sim.map.w;
    request.y = startTile / sim.map.w;
    request.race = static_cast<worldbox::agent::Race>(race);
    request.stats.maxHealth = raceDef.hp;
    request.stats.attack = raceDef.attack;
    request.stats.speed = raceDef.speed;
    request.stats.intelligence = raceDef.intel;
    request.task.type = "explore_region";
    request.task.title = "Khám phá khu vực";
    request.task.targetX = targetTile % sim.map.w;
    request.task.targetY = targetTile / sim.map.w;
    request.task.radius = 4;
    return agents_->spawnAgent(request);
}

worldbox::agent::AgentId AgentIntegration::spawnExplorerAt(
    Sim& sim, int race, float x, float y, const std::string& name) {
    if (!validRace(race)) throw std::invalid_argument("race không hợp lệ");
    if (!sim.map.in(static_cast<int>(x), static_cast<int>(y))) {
        throw std::runtime_error("điểm spawn nằm ngoài bản đồ");
    }
    const int tx = static_cast<int>(x), ty = static_cast<int>(y);
    const int tile = sim.map.idx(tx, ty);
    if (!validLandTile(sim, tx, ty)) {
        throw std::runtime_error("điểm spawn phải là ô đất trống");
    }

    const int owner = sim.map.tiles[tile].ownerCivId;
    const Civ* civ = sim.civ(owner);
    if (civ != nullptr && civ->alive && civ->race == race) {
        // Điểm đặt trong lãnh thổ cùng chủng tộc là hợp lệ.
    } else {
        bool foundRace = false;
        for (const Civ& candidate : sim.civs) {
            if (candidate.alive && candidate.race == race) { foundRace = true; break; }
        }
        (void)foundRace;   // đặt ở đâu cũng được
    }

    const int targetTile = findExploreTarget(sim, tile);
    if (targetTile < 0) throw std::runtime_error("không tìm thấy vùng đất để khám phá");
    const auto& raceDef = sim.cfg.races[race];
    worldbox::agent::SpawnRequest request;
    request.x = tx;
    request.y = ty;
    request.race = static_cast<worldbox::agent::Race>(race);
    request.stats.maxHealth = raceDef.hp;
    request.stats.attack = raceDef.attack;
    request.stats.speed = raceDef.speed;
    request.stats.intelligence = raceDef.intel;
    request.task.type = "explore_region";
    request.task.title = name.empty() ? "Agent" : name;
    request.task.targetX = targetTile % sim.map.w;
    request.task.targetY = targetTile / sim.map.w;
    request.task.radius = 4;
    return agents_->spawnAgent(request);
}

void AgentIntegration::update(Sim& sim) {
    if (exploredWidth_ != static_cast<std::size_t>(sim.map.w) ||
        exploredHeight_ != static_cast<std::size_t>(sim.map.h)) {
        exploredWidth_ = static_cast<std::size_t>(sim.map.w);
        exploredHeight_ = static_cast<std::size_t>(sim.map.h);
        explored_.assign(exploredWidth_ * exploredHeight_, 0);
    }

    for (std::size_t i = 0; i < sim.ag.size(); ++i) {
        const AgentId id = sim.ag.controllerId[i];
        if (id == worldbox::agent::InvalidAgentId || id >= kMissionIdBase) continue;
        if (!agents_->status(id)) {
            sim.log(0, "Agent %u không có controller runtime; trả về FSM",
                    static_cast<unsigned>(id));
            sim.ag.controllerId[i] = worldbox::agent::InvalidAgentId;
            sim.ag.flags[i] &= static_cast<std::uint8_t>(~F_RL_CONTROLLED);
            continue;
        }
        const int centerX = static_cast<int>(sim.ag.x[i]);
        const int centerY = static_cast<int>(sim.ag.y[i]);
        for (int dy = -4; dy <= 4; ++dy) {
            for (int dx = -4; dx <= 4; ++dx) {
                if (std::abs(dx) + std::abs(dy) > 4) continue;
                const int x = centerX + dx;
                const int y = centerY + dy;
                if (sim.map.in(x, y)) {
                    explored_[static_cast<std::size_t>(tileKey(sim, x, y))] = 1;
                }
            }
        }
    }

    {
        SimWorldState world(sim, explored_, lastPositions_);
        agents_->update(world);
    }
    for (const Action& action : agents_->actionBus().drain()) {
        applyAction(sim, action);
    }
    // ghi nhớ vị trí để lần sau tính vận tốc của agent
    lastPositions_.clear();
    for (std::size_t i = 0; i < sim.ag.size(); ++i)
        if (sim.ag.controllerId[i] != worldbox::agent::InvalidAgentId)
            lastPositions_[sim.ag.controllerId[i]] = {sim.ag.x[i], sim.ag.y[i]};
}

void AgentIntegration::saveAll() const {
    agents_->saveAll();
}

void AgentIntegration::reconcileAfterLoad(Sim& sim) {
    agents_->actionBus().clear();
    for (const auto& status : agents_->statuses()) {
        if (findControllerIndex(sim, status.id) < 0) {
            agents_->forgetAgent(status.id);
        }
    }
    for (std::size_t i = 0; i < sim.ag.size(); ++i) {
        const AgentId id = sim.ag.controllerId[i];
        if (id != worldbox::agent::InvalidAgentId && id < kMissionIdBase && !agents_->status(id)) {
            sim.ag.controllerId[i] = worldbox::agent::InvalidAgentId;
            sim.ag.flags[i] &= static_cast<std::uint8_t>(~F_RL_CONTROLLED);
        }
    }
}

void AgentIntegration::resetForNewWorld() {
    saveAll();
    agents_ = std::make_unique<worldbox::agent::AgentSystem>(config_);
    explored_.clear();
    lastPositions_.clear();
    exploredWidth_ = 0;
    exploredHeight_ = 0;
}

std::optional<worldbox::agent::AgentStatus> AgentIntegration::statusOf(worldbox::agent::AgentId id) const {
    return agents_->status(id);
}

std::vector<worldbox::agent::AgentStatus> AgentIntegration::statuses() const {
    return agents_->statuses();
}

std::optional<worldbox::agent::Observation> AgentIntegration::observationOf(const Sim& sim, worldbox::agent::AgentId id) const {
    SimWorldState world(sim, explored_, lastPositions_);
    const auto me = world.agent(id);
    if (!me) return std::nullopt;
    const auto own = me->civilizationId ? world.civilization(me->civilizationId) : std::nullopt;
    return worldbox::agent::ObservationBuilder::build(*me, own, std::nullopt, worldbox::agent::TaskObjective{}, 0);
}

std::size_t AgentIntegration::size() const {
    return agents_->statuses().size();
}

} // namespace wb
