#include "systems/SettlementSystem.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

#include "systems/CivSystem.hpp"

namespace wb {
namespace settlements {
namespace {

constexpr float kClusterRadiusSquared = 14.0f * 14.0f;

struct Cluster {
    Settlement view;
};

void claimBuildingArea(Sim& sim, const Settlement& town, int buildingIndex) {
    if (town.id < 0 || town.id >= sim.map.count() ||
        buildingIndex < 0 || buildingIndex >= static_cast<int>(sim.blds.size())) return;
    const Building& building = sim.blds[buildingIndex];
    if (!building.alive || !building.done || building.civ != town.civId) return;

    const int radius = std::max(0, sim.cfg.blds[building.type].claim);
    const int radiusSquared = radius * radius;
    const int cx = building.tile % sim.map.w, cy = building.tile / sim.map.w;
    for (int y = cy - radius; y <= cy + radius; ++y)
        for (int x = cx - radius; x <= cx + radius; ++x) {
            if (!sim.map.in(x, y)) continue;
            const int dx = x - cx, dy = y - cy;
            if (dx * dx + dy * dy > radiusSquared) continue;
            const int tile = sim.map.idx(x, y);
            if (sim.map.tiles[tile].ownerCivId != town.civId ||
                sim.map.settlementOwner[tile] >= 0) continue;
            sim.map.settlementOwner[tile] = town.id;
        }
}

int tileDistanceSquared(const Sim& sim, int tile, float x, float y) {
    const float dx = (tile % sim.map.w + 0.5f) - x;
    const float dy = (tile / sim.map.w + 0.5f) - y;
    return static_cast<int>(dx * dx + dy * dy);
}

std::string generatedName(const Sim& sim, const Civ& civ, int anchorTile) {
    const uint64_t seed = sim.seed ^ (static_cast<uint64_t>(civ.id) << 48) ^
                          (static_cast<uint64_t>(static_cast<uint32_t>(anchorTile)) * 0x9E3779B97F4A7C15ULL);
    Rng rng(seed);
    return civsys::genName(rng, civ.race);
}

}  // namespace

std::vector<Settlement> collect(const Sim& sim, int civId) {
    const Civ* civ = sim.civ(civId);
    if (!civ || !civ->alive || sim.map.w <= 0) return {};

    std::vector<Cluster> clusters;
    if (civ->capital >= 0 && civ->capital < sim.map.count()) {
        Cluster capital;
        capital.view.civId = civId;
        capital.view.id = civ->capital;
        capital.view.centerTile = civ->capital;
        capital.view.anchorTile = civ->capital;
        capital.view.capital = true;
        clusters.push_back(std::move(capital));
    }

    for (int bi = 0; bi < static_cast<int>(sim.blds.size()); ++bi) {
        const Building& building = sim.blds[bi];
        if (!building.alive || !building.done || building.civ != civId ||
            building.tile < 0 || building.tile >= sim.map.count()) continue;

        int best = -1;
        int bestDistance = static_cast<int>(kClusterRadiusSquared);
        for (int i = 0; i < static_cast<int>(clusters.size()); ++i) {
            const int center = clusters[i].view.centerTile;
            const int distance = tileDistanceSquared(sim, building.tile, center % sim.map.w, center / sim.map.w);
            if (distance <= bestDistance) { best = i; bestDistance = distance; }
        }
        if (best < 0) {
            Cluster cluster;
            cluster.view.civId = civId;
            cluster.view.id = building.tile;
            cluster.view.centerTile = building.tile;
            cluster.view.anchorTile = building.tile;
            clusters.push_back(std::move(cluster));
            best = static_cast<int>(clusters.size()) - 1;
        }

        Cluster& cluster = clusters[best];
        if (cluster.view.id < 0) {
            cluster.view.id = building.tile;
            cluster.view.anchorTile = building.tile;
            cluster.view.centerTile = building.tile;
        }
        cluster.view.buildings.push_back(bi);
    }

    if (clusters.empty()) return {};

    for (size_t i = 0; i < sim.ag.size(); ++i) {
        if (sim.ag.civ[i] != civId) continue;
        int best = 0;
        float bestDistance = 1e30f;
        for (int j = 0; j < static_cast<int>(clusters.size()); ++j) {
            const int tile = clusters[j].view.centerTile;
            const float dx = sim.ag.x[i] - (tile % sim.map.w + 0.5f);
            const float dy = sim.ag.y[i] - (tile / sim.map.w + 0.5f);
            const float distance = dx * dx + dy * dy;
            if (distance < bestDistance) { best = j; bestDistance = distance; }
        }
        ++clusters[best].view.population;
        if (sim.ag.role[i] == ROLE_SOLDIER) ++clusters[best].view.soldiers;
    }

    std::vector<Settlement> result;
    result.reserve(clusters.size());
    for (Cluster& cluster : clusters) {
        Settlement& town = cluster.view;
        if (!town.capital && town.buildings.size() < 2 && town.population < 3) continue;
        town.name = generatedName(sim, *civ, town.anchorTile);
        result.push_back(std::move(town));
    }
    return result;
}

int atTile(const Sim& sim, int civId, int tile, const std::vector<Settlement>& towns) {
    if (tile < 0 || tile >= sim.map.count() ||
        tile >= static_cast<int>(sim.map.settlementOwner.size())) return -1;
    const int owner = sim.map.settlementOwner[tile];
    if (owner < 0) return -1;
    for (int i = 0; i < static_cast<int>(towns.size()); ++i) {
        const Settlement& town = towns[i];
        if (town.civId == civId && town.id == owner) return i;
    }
    return -1;
}

void claimBuildingTerritory(Sim& sim, int buildingIndex) {
    if (buildingIndex < 0 || buildingIndex >= static_cast<int>(sim.blds.size())) return;
    const Building& building = sim.blds[buildingIndex];
    if (!building.alive || !building.done) return;
    const std::vector<Settlement> towns = collect(sim, building.civ);
    for (const Settlement& town : towns) {
        if (town.id < 0) continue;
        if (std::find(town.buildings.begin(), town.buildings.end(), buildingIndex) ==
            town.buildings.end()) continue;
        for (int member : town.buildings) claimBuildingArea(sim, town, member);
        return;
    }
}

void recomputeTerritories(Sim& sim) {
    const int tileCount = sim.map.count();
    if (static_cast<int>(sim.map.settlementOwner.size()) != tileCount)
        sim.map.settlementOwner.assign(tileCount, -1);

    std::vector<Settlement> towns;
    for (const Civ& civ : sim.civs) {
        if (!civ.alive) continue;
        std::vector<Settlement> own = collect(sim, civ.id);
        towns.insert(towns.end(), own.begin(), own.end());
    }

    std::vector<uint8_t> settlementCiv(tileCount, 0);
    for (const Settlement& town : towns)
        if (town.id >= 0 && town.id < tileCount)
            settlementCiv[town.id] = static_cast<uint8_t>(town.civId);

    for (int tile = 0; tile < tileCount; ++tile) {
        const int owner = sim.map.settlementOwner[tile];
        if (owner < 0) continue;
        if (owner >= tileCount || settlementCiv[owner] == 0 ||
            sim.map.tiles[tile].ownerCivId != settlementCiv[owner])
            sim.map.settlementOwner[tile] = -1;
    }

    for (const Settlement& town : towns)
        for (int building : town.buildings)
            claimBuildingArea(sim, town, building);
}

}  // namespace settlements
}  // namespace wb
