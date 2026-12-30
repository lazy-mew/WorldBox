#include "systems/BuildSystem.hpp"

#include <cstdio>

#include "systems/SettlementSystem.hpp"
#include "systems/TerrainGen.hpp"

constexpr int kZoneRadius = 5;
constexpr int kMaxBuildingsInZone = 8;

namespace wb {
namespace buildsys {

bool isMilitaryBuilding(const Config& config, int type) {
    return type > BLD_NONE && type < BLD_COUNT &&
           config.blds[type].category == BuildingCategory::Military;
}

int buildingCapacity(const BuildingDef& definition) {
    return std::clamp(definition.workerCapacity, 5, 50);
}

int occupiedCount(const Sim& s, int bi) {
    if (bi < 0 || bi >= (int)s.blds.size()) return 0;
    int count = 0;
    for (int i = 0; i < (int)s.ag.size(); i++)
        if (!(s.ag.flags[i] & F_DEAD) && s.ag.state[i] == S_INSIDE && s.ag.target[i] == bi) ++count;
    return count;
}

float storageCapacity(const Building& b) {
    if (!b.alive || !b.done || b.type != BLD_STORAGE) return 0;
    return 500; // 500 đơn vị sức chứa kho
}

static float resourceWeight(int resource) {
    switch (resource) {
        case R_IRON: case R_GOLD: case R_DIAMOND: case R_GEMS: case R_TITANIUM:
            return 2.0f;
        case R_METAL:
            return 0.5f;
        default:
            return 1.0f;
    }
}

float storageUsed(const Building& b) {
    float used = 0;
    for (int r = R_WOOD; r < R_COUNT; r++) used += b.stock[r] * resourceWeight(r);
    return used;
}

bool addToStorage(Sim& s, int bi, int resource, float amount) {
    if (resource <= R_NONE || resource >= R_COUNT || amount <= 0 || bi < 0 || bi >= (int)s.blds.size()) return false;
    Building& b = s.blds[bi];
    if (!b.alive || !b.done || b.type != BLD_STORAGE) return false;
    const float needed = amount * resourceWeight(resource);
    if (storageUsed(b) + needed > storageCapacity(b) + 1e-3f) {
        amount = std::min(amount, (storageCapacity(b) - storageUsed(b)) / resourceWeight(resource));
        if (amount <= 0) return false;
    }
    b.stock[resource] += amount;
    if (Civ* c = s.civ(b.civ)) c->stock[resource] += amount;
    return true;
}

bool canAfford(const Civ& c, const BuildingDef& d) {
    for (int r = 1; r < R_COUNT; r++)
        if (c.stock[r] + 1e-3f < (float)d.cost[r]) return false;
    return true;
}

int housingOf(const Sim& s, const Civ& c, int type) {
    const BuildingDef& d = s.cfg.blds[type];
    if (d.housing <= 0) return 0;
    return d.housing + (type == BLD_HOUSE ? c.era / 2 : 0);   // nhà nâng cấp theo kỷ nguyên
}

bool canBuildAt(const Sim& s, const Civ& c, int type, int tile) {
    const WorldMap& m = s.map;
    if (tile < 0 || tile >= m.count()) return false;
    const Tile& t = m.tiles[tile];
    if (t.height < 0 || t.height > 70 || t.biome == B_WATER || t.biome == B_MOUNTAIN) return false;
    if (t.resource != R_NONE || m.bldAt[tile] >= 0 || m.fire[tile]) return false;
    if (t.ownerCivId != 0 && t.ownerCivId != c.id) return false;
    if (t.biome == B_VOLCANIC && !(s.cfg.races[c.race].heatResist || c.era >= 3)) return false;
    if (s.cfg.blds[type].harbor) {
        int x = tile % m.w, y = tile / m.w;
        bool coast = false;
        for (int dy = -1; dy <= 1 && !coast; dy++)
            for (int dx = -1; dx <= 1; dx++)
                if (m.in(x + dx, y + dy) && m.tiles[m.idx(x + dx, y + dy)].height < 0) { coast = true; break; }
        if (!coast) return false;
    }
    return true;
}

static float siteTerrainScore(const WorldMap& m, int tile) {
    if (tile < 0 || tile >= m.count()) return -10.0f;

    const int x = tile % m.w, y = tile / m.w;
    const Tile& t = m.tiles[tile];
    float score = 0.0f;

    switch (t.biome) {
        case B_PLAINS: score += 3.0f; break;
        case B_JUNGLE: score += 2.0f; break;
        case B_DESERT: score -= 2.0f; break;
        case B_TUNDRA: score -= 2.0f; break;
        case B_VOLCANIC: score -= 4.0f; break;
        case B_MOUNTAIN: score -= 5.0f; break;
        default: score -= 3.0f; break;
    }

    if (t.height >= 5 && t.height <= 25) score += 3.0f;
    else if (t.height > 25 && t.height <= 45) score += 1.0f;
    else if (t.height > 45) score -= 2.0f;
    else if (t.height < 0) score -= 5.0f;

    float heightVariation = 0.0f;
    int neighbours = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            const int nx = x + dx, ny = y + dy;
            if (!m.in(nx, ny)) continue;
            const Tile& n = m.at(nx, ny);
            if (n.height >= 0)
                heightVariation += std::abs(t.height - n.height);
            else
                heightVariation += 8.0f;
            neighbours++;
        }
    if (neighbours > 0) {
        heightVariation /= neighbours;
        if (heightVariation <= 5.0f) score += 2.0f;
        else if (heightVariation <= 12.0f) score += 0.5f;
        else score -= 2.0f;
    }

    bool nearWater = false;
    for (int dy = -1; dy <= 1 && !nearWater; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            const int nx = x + dx, ny = y + dy;
            if (m.in(nx, ny) && m.at(nx, ny).height < 0) {
                nearWater = true;
                break;
            }
        }
    if (nearWater) score += 0.8f;

    return score;
}

// Thêm vào đầu BuildSystem.cpp (trong namespace wb::buildsys)
int countBuildingsInRadius(const Sim& s, int civId, int cx, int cy, int radius) {
    const WorldMap& m = s.map;
    const int r2 = radius * radius;
    int count = 0;
    for (int dy = -radius; dy <= radius; dy++)
        for (int dx = -radius; dx <= radius; dx++) {
            const int x = cx + dx, y = cy + dy;
            if (!m.in(x, y) || dx*dx + dy*dy > r2) continue;
            const int bi = m.bldAt[m.idx(x, y)];
            if (bi >= 0 && s.blds[bi].alive && s.blds[bi].civ == civId) ++count;
        }
    return count;
}

int findSite(Sim& s, const Civ& c, int type, int centerTile) {
    const WorldMap& m = s.map;
    if (centerTile < 0) centerTile = c.capital;
    if (centerTile < 0 || centerTile >= m.count()) return -1;
    const BuildingDef& d = s.cfg.blds[type];
    const int cx = centerTile % m.w, cy = centerTile / m.w;
    const float R = std::min(centerTile == c.capital ? 38.0f : 16.0f,
                             5.0f + std::sqrt((float)std::max(c.pop, 4)) * 1.8f + (d.harbor ? 14.0f : 0.0f));
    const bool far = d.category == BuildingCategory::Military && d.defense > 0;
    const bool dense = d.category == BuildingCategory::Production && d.food > 0;
    int best = -1;
    float bestScore = -1e9f;
    const int tries = d.harbor ? 120 : 45;
    for (int k = 0; k < tries; k++) {
        float ang = s.rng.f() * 6.2831853f;
        float rr = R * std::sqrt(s.rng.f());
        int x = cx + (int)std::lround(std::cos(ang) * rr), y = cy + (int)std::lround(std::sin(ang) * rr);
        if (!m.in(x, y)) continue;
        int i = m.idx(x, y);
        if (!canBuildAt(s, c, type, i)) continue;

        if (countBuildingsInRadius(s, c.id, x, y, kZoneRadius) >= kMaxBuildingsInZone)
            continue;
        if (!dense) {   // chừa lối đi: không sát công trình khác
            bool crowded = false;
            const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
            for (int q = 0; q < 4; q++)
                if (m.in(x + ox[q], y + oy[q]) && m.bldAt[m.idx(x + ox[q], y + oy[q])] >= 0) { crowded = true; break; }
            if (crowded) continue;
        }
        float dist = std::sqrt((float)((x - cx) * (x - cx) + (y - cy) * (y - cy)));
        float sc = far ? dist : -dist;
        if (dense) sc = -std::abs(dist - R * 0.55f);
        sc += siteTerrainScore(m, i) * 1.8f;

        float populationDensity = 0.0f;
        for (size_t ai = 0; ai < s.ag.size(); ai++) {
            if (s.ag.civ[ai] != c.id) continue;
            const float dx = s.ag.x[ai] - (x + 0.5f);
            const float dy = s.ag.y[ai] - (y + 0.5f);
            if (dx * dx + dy * dy <= 25.0f) populationDensity += 1.0f;
        }
        for (int bi = 0; bi < (int)s.blds.size(); bi++) {
            const Building& b = s.blds[bi];
            if (!b.alive || !b.done || b.civ != c.id) continue;
            const int bx = b.tile % m.w, by = b.tile / m.w;
            const int dx = bx - x, dy = by - y;
            if (dx * dx + dy * dy <= 25) populationDensity += 0.75f;
        }
        sc += std::min(populationDensity, 12.0f) * 0.6f;
        sc += s.rng.f() * 2.5f;
        if (sc > bestScore) { bestScore = sc; best = i; }
    }
    return best;
}

int place(Sim& s, int civId, int type, int tile, bool instant) {
    Civ* c = s.civ(civId);
    if (!c || s.map.bldAt[tile] >= 0) return -1;
    const BuildingDef& d = s.cfg.blds[type];
    if (!instant)
        for (int r = 1; r < R_COUNT; r++) c->stock[r] -= (float)d.cost[r];
    int bi;
    if (!s.freeBld.empty()) { bi = s.freeBld.back(); s.freeBld.pop_back(); }
    else { bi = (int)s.blds.size(); s.blds.emplace_back(); }
    Building& b = s.blds[bi];
    b = Building{};
    b.type = (uint8_t)type; b.civ = (uint8_t)civId; b.alive = true; b.tile = tile;
    b.maxhp = d.hp * s.cfg.races[c->race].durability * (1.0f + 0.12f * c->era);
    b.hp = b.maxhp;
    s.map.bldAt[tile] = bi;
    if (instant) complete(s, bi);
    s.map.markDirty(tile);
    return bi;
}

void claimBuilding(Sim& s, int bi) {
    Building& b = s.blds[bi];
    const BuildingDef& d = s.cfg.blds[b.type];
    WorldMap& m = s.map;
    const int cx = b.tile % m.w, cy = b.tile / m.w, R = d.claim;
    for (int y = cy - R; y <= cy + R; y++)
        for (int x = cx - R; x <= cx + R; x++) {
            if (!m.in(x, y)) continue;
            float dd = std::sqrt((float)((x - cx) * (x - cx) + (y - cy) * (y - cy)));
            if (dd > R) continue;
            int i = m.idx(x, y);
            Tile& t = m.tiles[i];
            if (t.height < 0) continue;
            const int occupiedBuilding = m.bldAt[i];
            if (occupiedBuilding >= 0 && occupiedBuilding != bi &&
                occupiedBuilding < (int)s.blds.size() &&
                s.blds[occupiedBuilding].alive && s.blds[occupiedBuilding].done) continue;
            float sc = d.claimStr * (1.0f - dd / (R + 1.0f)) + 0.01f;
            if (i == b.tile || sc > m.claim[i] || t.ownerCivId == b.civ) {
                if (t.ownerCivId != b.civ) m.ownerDirty = true;
                if (sc > m.claim[i]) m.claim[i] = sc;
                t.ownerCivId = b.civ;
            }
        }
}

void complete(Sim& s, int bi) {
    Building& b = s.blds[bi];
    Civ* c = s.civ(b.civ);
    b.done = true; b.progress = s.cfg.blds[b.type].work;
    s.map.tiles[b.tile].buildingId = b.type;
    claimBuilding(s, bi);
    settlements::claimBuildingTerritory(s, bi);
    s.map.markDirty(b.tile);
    if (c && b.type == BLD_TOWNHALL && c->capital < 0) c->capital = b.tile;
    if (c && (b.type == BLD_CASTLE || b.type == BLD_PARLIAMENT || b.type == BLD_MONOLITH || b.type == BLD_ACADEMY) && c->bcount[b.type] == 0)
        s.log(3, "%s hoàn thành công trình %s", s.civName(b.civ).c_str(), s.cfg.blds[b.type].name.c_str());
}

void destroy(Sim& s, int bi, int byCiv) {
    if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive) return;
    Building& b = s.blds[bi];
    const BuildingDef& d = s.cfg.blds[b.type];
    if (b.done && byCiv > 0 && (b.type == BLD_TOWNHALL || b.type == BLD_CASTLE || b.type == BLD_PARLIAMENT || b.type == BLD_TEMPLE))
        s.log(1, "%s phá hủy %s của %s", s.civName(byCiv).c_str(), d.name.c_str(), s.civName(b.civ).c_str());
    Civ* c = s.civ(b.civ);
    if (c) {
        for (int r = R_WOOD; r < R_COUNT; r++)
            c->stock[r] = std::max(0.f, c->stock[r] - b.stock[r]);
    }
    if (c && c->capital == b.tile && (b.type == BLD_TOWNHALL)) c->capital = -1;
    s.map.bldAt[b.tile] = -1;
    s.map.tiles[b.tile].buildingId = 0;
    s.map.markDirty(b.tile);
    b.alive = false;
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if (!(s.ag.flags[i] & F_DEAD) && s.ag.state[i] == S_INSIDE && s.ag.target[i] == bi) {
            s.ag.x[i] = b.tile % s.map.w + 0.5f;
            s.ag.y[i] = b.tile / s.map.w + 0.5f;
            s.ag.path[i].clear();
            s.ag.goal[i] = -1;
            s.ag.target[i] = -1;
            s.ag.state[i] = S_IDLE;
        }
    }
    s.freeBld.push_back(bi);
    // thợ/nhà nghiên cứu đang gắn với công trình sẽ tự bỏ mục tiêu ở lần think kế tiếp
}

// ----------------------------------------------------------------------------- recount
void recount(Sim& s) {
    const int n = (int)s.civs.size();
    if ((int)s.cache.size() < n) s.cache.resize(n);
    for (int i = 0; i < n; i++) {
        CivCache& cc = s.cache[i];
        cc.dropoffs.clear(); cc.houses.clear(); cc.sites.clear(); cc.research.clear(); cc.military.clear();
        Civ& c = s.civs[i];
        std::memset(c.bcount, 0, sizeof(c.bcount));
        c.capacity = 0; c.buildResearch = 0; c.craftRate = 0; c.trainRate = 0; c.tradeRate = 0;
    }
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        Building& b = s.blds[bi];
        if (!b.alive) continue;
        Civ* c = s.civ(b.civ);
        if (!c || !c->alive) { destroy(s, bi, 0); continue; }
        CivCache& cc = s.cache[b.civ - 1];
        if (!b.done) { cc.sites.push_back(bi); continue; }
        const BuildingDef& d = s.cfg.blds[b.type];
        c->bcount[b.type]++;
        c->capacity += housingOf(s, *c, b.type);
        if (d.dropoff) cc.dropoffs.push_back(bi);
        if (b.type == BLD_HOUSE || b.type == BLD_TOWNHALL) cc.houses.push_back(bi);
        if (d.research > 0) { cc.research.push_back(bi); c->buildResearch += d.research * (1.0f + 0.35f * std::min(b.slots, 5)); }
        if (d.train > 0) cc.military.push_back(bi);
        c->craftRate += d.craft; c->trainRate += d.train; c->tradeRate += d.trade;
    }
    // chọn lại thủ đô nếu mất
    for (int i = 0; i < n; i++) {
        Civ& c = s.civs[i];
        if (!c.alive) continue;
        bool ok = false;
        if (c.capital >= 0 && c.capital < s.map.count()) {
            const int bi = s.map.bldAt[c.capital];
            if (bi >= 0 && bi < (int)s.blds.size()) {
                const Building& capital = s.blds[bi];
                ok = capital.alive && capital.done && capital.civ == c.id && capital.tile == c.capital;
            }
        }
        if (!ok) c.capital = -1;
        if (c.capital < 0) {
            const CivCache& cc = s.cache[i];
            if (!cc.dropoffs.empty()) {
                c.capital = s.blds[cc.dropoffs[0]].tile;
                if (s.rng.chance(0.2f)) s.log(3, "%s dời thủ đô", s.civName(c.id).c_str());
            } else if (!cc.houses.empty()) c.capital = s.blds[cc.houses[0]].tile;
        }
    }
}

// ------------------------------------------------------------------------- territory
void recomputeTerritory(Sim& s) {
    WorldMap& m = s.map;
    for (int i = 0; i < m.count(); i++) { m.tiles[i].ownerCivId = 0; m.claim[i] = 0; }
    for (int bi = 0; bi < (int)s.blds.size(); bi++)
        if (s.blds[bi].alive && s.blds[bi].done) claimBuilding(s, bi);
    settlements::recomputeTerritories(s);
    // ma sát biên giới
    std::memset(s.friction, 0, sizeof(s.friction));
    for (int y = 0; y < m.h - 1; y++)
        for (int x = 0; x < m.w - 1; x++) {
            int a = m.tiles[m.idx(x, y)].ownerCivId;
            int r = m.tiles[m.idx(x + 1, y)].ownerCivId, d = m.tiles[m.idx(x, y + 1)].ownerCivId;
            if (a && r && a != r) { s.friction[a][r] += 1; s.friction[r][a] += 1; }
            if (a && d && a != d) { s.friction[a][d] += 1; s.friction[d][a] += 1; }
        }
    m.ownerDirty = true;
}

namespace {

int frontierExposure(const Sim& s, const Civ& c, int centerTile) {
    const int cx = centerTile % s.map.w, cy = centerTile / s.map.w;
    int exposure = 0;
    for (int y = cy - 4; y <= cy + 4; ++y)
        for (int x = cx - 4; x <= cx + 4; ++x) {
            if (!s.map.in(x, y)) continue;
            const int tile = s.map.idx(x, y);
            if (s.map.tiles[tile].ownerCivId != c.id) continue;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if (dx == 0 && dy == 0) continue;
                    const int nx = x + dx, ny = y + dy;
                    if (s.map.in(nx, ny) && s.map.tiles[s.map.idx(nx, ny)].ownerCivId != c.id)
                        ++exposure;
                }
        }
    return std::min(exposure, 24);
}

bool nearCoast(const Sim& s, int centerTile) {
    const int cx = centerTile % s.map.w, cy = centerTile / s.map.w;
    for (int y = cy - 4; y <= cy + 4; ++y)
        for (int x = cx - 4; x <= cx + 4; ++x)
            if (s.map.in(x, y) && s.map.tiles[s.map.idx(x, y)].height < 0) return true;
    return false;
}

int nearbyMineralTiles(const Sim& s, int centerTile) {
    const int cx = centerTile % s.map.w, cy = centerTile / s.map.w;
    int count = 0;
    for (int y = cy - 7; y <= cy + 7; ++y)
        for (int x = cx - 7; x <= cx + 7; ++x)
            if (s.map.in(x, y)) {
                const uint8_t resource = s.map.tiles[s.map.idx(x, y)].resource;
                if (resource == R_STONE || resource == R_IRON || resource == R_GOLD ||
                    resource == R_DIAMOND || resource == R_GEMS || resource == R_TITANIUM)
                    ++count;
            }
    return count;
}

float settlementPriority(const Sim& s, const Civ& c, const settlements::Settlement& town, int type) {
    const BuildingDef& definition = s.cfg.blds[type];
    int localCount[BLD_COUNT] = {};
    int localMilitary = 0, localFood = 0, localAcademic = 0;
    int localCapacity = 0;
    for (int bi : town.buildings) {
        if (bi < 0 || bi >= (int)s.blds.size()) continue;
        const Building& building = s.blds[bi];
        if (!building.alive || !building.done) continue;
        ++localCount[building.type];
        const BuildingDef& local = s.cfg.blds[building.type];
        localMilitary += local.category == BuildingCategory::Military;
        localFood += local.food > 0;
        localAcademic += local.research > 0;
        localCapacity += housingOf(s, c, building.type);
    }

    const int frontier = frontierExposure(s, c, town.centerTile);
    const bool coastal = nearCoast(s, town.centerTile);
    const int minerals = nearbyMineralTiles(s, town.centerTile);
    const float organization = clampf((c.intel - 0.3f) * 1.4f, 0.0f, 1.0f);
    float score = std::min(town.population, 60) * 0.08f;
    if (town.capital) score += (definition.category == BuildingCategory::Academic ||
                                definition.category == BuildingCategory::Administration) ? 8.0f : 0.0f;

    if (definition.housing > 0)
        score += std::max(0, town.population - localCapacity) * 0.45f - localCount[type] * 3.0f;
    if (definition.food > 0) {
        score += (c.foodRate < 0.1f ? 12.0f : 0.0f) + std::min(town.population, 40) * 0.18f;
        score += s.map.tiles[town.centerTile].biome == B_PLAINS ||
                 s.map.tiles[town.centerTile].biome == B_JUNGLE ? 4.0f : 0.0f;
        score -= localFood * 7.0f;
    }
    if (definition.category == BuildingCategory::Military) {
        score += organization * (frontier * (0.35f + s.knowledge.modifier(c.id, "defense_priority")) * 0.8f);
        score += c.atWar ? 10.0f : 0.0f;
        score -= localMilitary * 6.0f;
    }
    if (definition.defense > 0)
        score += organization * frontier * (0.45f + s.knowledge.modifier(c.id, "defense_priority"));
    if (definition.research > 0)
        score += organization * (town.capital ? 8.0f : 0.0f) - localAcademic * 4.0f;
    if (definition.dropoff && localCount[BLD_STORAGE] == 0) score += 7.0f;
    if (definition.market && coastal) score += 5.0f;
    if (definition.harbor) score += coastal ? 12.0f : -20.0f;
    if (type == BLD_WORKSHOP || type == BLD_FOUNDRY)
        score += std::min(minerals, 12) * 0.55f;
    score -= localCount[type] * 5.0f;
    return score;
}

bool hasLocalReplacement(const Sim& s, const Civ& c, const Building& oldBuilding) {
    const BuildingDef& oldDefinition = s.cfg.blds[oldBuilding.type];
    const int ox = oldBuilding.tile % s.map.w, oy = oldBuilding.tile / s.map.w;
    for (const Building& candidate : s.blds) {
        if (&candidate == &oldBuilding || !candidate.alive || !candidate.done || candidate.civ != c.id) continue;
        const BuildingDef& replacement = s.cfg.blds[candidate.type];
        if (replacement.category != oldDefinition.category ||
            (replacement.gov >= 0 && replacement.gov != c.gov)) continue;
        const int dx = candidate.tile % s.map.w - ox, dy = candidate.tile / s.map.w - oy;
        if (dx * dx + dy * dy > 14 * 14) continue;
        if ((oldDefinition.dropoff && !replacement.dropoff) ||
            (oldDefinition.food > 0 && replacement.food <= 0) ||
            (oldDefinition.research > 0 && replacement.research <= 0) ||
            (oldDefinition.train > 0 && replacement.train <= 0) ||
            (oldDefinition.harbor && !replacement.harbor) ||
            (oldDefinition.market && !replacement.market) ||
            (oldDefinition.defense > 0 && replacement.defense <= 0)) continue;
        return true;
    }
    return false;
}

bool reformObsoleteBuildings(Sim& s, Civ& c) {
    const float urbanReform = s.knowledge.modifier(c.id, "urban_reform");
    const float intelThreshold = 0.52f + 0.035f * c.gov - std::min(0.1f, urbanReform * 0.25f);
    if (c.gov == GOV_TRIBAL || c.era < 2 || c.intel < intelThreshold) return false;

    for (int bi = 0; bi < (int)s.blds.size(); ++bi) {
        const Building& building = s.blds[bi];
        if (!building.alive || !building.done || building.civ != c.id) continue;
        const BuildingDef& definition = s.cfg.blds[building.type];
        if (definition.gov < 0 || definition.gov >= c.gov || c.era < definition.minEra + 1 ||
            !hasLocalReplacement(s, c, building)) continue;

        int utilityCount = 0, researchCount = 0, militaryCount = 0, capacityAfter = c.capacity;
        for (const Building& other : s.blds) {
            if (!other.alive || !other.done || other.civ != c.id || &other == &building) continue;
            const BuildingDef& otherDefinition = s.cfg.blds[other.type];
            utilityCount += definition.dropoff && otherDefinition.dropoff;
            utilityCount += definition.food > 0 && otherDefinition.food > 0;
            utilityCount += definition.research > 0 && otherDefinition.research > 0;
            utilityCount += definition.train > 0 && otherDefinition.train > 0 &&
                            (otherDefinition.gov < 0 || otherDefinition.gov == c.gov);
            utilityCount += definition.harbor && otherDefinition.harbor;
            utilityCount += definition.market && otherDefinition.market;
            researchCount += otherDefinition.research > 0;
            militaryCount += otherDefinition.defense > 0;
        }
        if ((definition.dropoff || definition.food > 0 || definition.research > 0 ||
             definition.train > 0 || definition.harbor || definition.market) && utilityCount == 0) continue;
        if (definition.research > 0 && researchCount == 0) continue;
        if (definition.defense > 0 && c.atWar && militaryCount == 0) continue;
        if (definition.housing > 0) {
            capacityAfter -= housingOf(s, c, building.type);
            if (capacityAfter < c.pop + 3) continue;
        }

        s.log(3, "%s tái quy hoạch và dỡ bỏ %s tại khu định cư cũ",
              s.civName(c.id).c_str(), definition.name.c_str());
        destroy(s, bi, 0);
        return true;
    }
    return false;
}

}  // namespace

// ------------------------------------------------------------------------------ planner
void plan(Sim& s, Civ& c) {
    const Config& cfg = s.cfg;
    CivCache& cc = s.cache[c.id - 1];
    if (c.capital < 0) return;
    c.plannerT += 1.5f;
    if (c.plannerT >= 30.0f) {
        c.plannerT -= 30.0f;
        if (reformObsoleteBuildings(s, c)) {
            recomputeTerritory(s);
            return;
        }
    }

    int pending[BLD_COUNT] = {0};
    for (int bi : cc.sites) pending[s.blds[bi].type]++;
    int pendingTotal = (int)cc.sites.size();

    // --- nhu cầu nền
    for (int r = 0; r < R_COUNT; r++) c.wanted[r] = 0;
    c.wanted[R_WOOD] = std::max(0.f, 45.f - c.stock[R_WOOD]);
    if (c.era >= 1) c.wanted[R_STONE] = std::max(0.f, 30.f - c.stock[R_STONE]);
    if (c.era < kEraCount - 1) {
        const EraDef& ne = cfg.eras[c.era + 1];
        if (c.discovered & (1 << ne.material))
            c.wanted[ne.material] += std::max(0.f, (float)ne.materialCost + 10.f - c.stock[ne.material]);
    }
    if (c.equipTier < c.era && c.craftRate > 0) {
        uint8_t mat = cfg.eras[c.era].material;
        c.wanted[mat] += std::max(0.f, 25.f + c.era * 6.f - c.stock[mat]);
    }
    if (c.era >= 3) c.wanted[R_GEMS] += std::max(0.f, 15.f - c.stock[R_GEMS]);
    if (c.era >= 3 && c.soldiers > 0) c.wanted[R_GOLD] += std::max(0.f, 20.f - c.stock[R_GOLD]);

    if (pendingTotal >= 1 + c.pop / 50) return;

    struct Cand { int type; float score; };
    Cand cands[BLD_COUNT];
    int nc = 0;
    const bool noDropoff = cc.dropoffs.empty();
    float pendingFood = 0;
    int pendingHousing = 0;
    for (int type = BLD_HOUSE; type < BLD_COUNT; type++) {
        const BuildingDef& pendingDef = cfg.blds[type];
        if (pendingDef.category == BuildingCategory::Production)
            pendingFood += pending[type] * pendingDef.food;
        if (pendingDef.category == BuildingCategory::Housing)
            pendingHousing += pending[type] * pendingDef.housing;
    }
    for (int t = BLD_HOUSE; t < BLD_COUNT; t++) {
        const BuildingDef& d = cfg.blds[t];
        if (d.minEra > c.era || (d.gov >= 0 && d.gov != c.gov) || c.pop < d.minPop) continue;
        if (!s.knowledge.allowsBuilding(c.id, d.key)) continue;
        int count = c.bcount[t] + pending[t];
        if (d.maxN && count >= d.maxN) continue;
        float sc = 0;
        if (d.category == BuildingCategory::Housing && d.housing > 0) {
            if (c.capacity + pendingHousing < c.pop + 6) sc = 100;
        } else if (d.category == BuildingCategory::Production && d.food > 0) {
            if (c.foodRate + pendingFood < 0.2f + c.pop * 0.004f) sc = (float)d.score;
        } else if (d.dropoff) {
            if (noDropoff) sc = 110;
            else if (count < 1 + c.pop / std::max(1, d.perPop)) sc = (float)d.score;
        } else {
            int limit = d.perPop > 0 ? 1 + c.pop / d.perPop : 1;
            if (count < limit) {
                sc = (float)d.score;
                if (d.category == BuildingCategory::Military && d.train > 0 && c.needSoldiers > 0) sc += 8;
            }
        }
        if (sc > 0) cands[nc++] = {t, sc + s.rng.f() * 3.0f};
    }
    std::sort(cands, cands + nc, [](const Cand& a, const Cand& b) { return a.score > b.score; });

    const std::vector<settlements::Settlement> towns = settlements::collect(s, c.id);
    int unaffordableNoted = 0;
    for (int k = 0; k < nc; k++) {
        const BuildingDef& d = cfg.blds[cands[k].type];
        if (!canAfford(c, d)) {
            if (unaffordableNoted < 2) {
                for (int r = 1; r < R_COUNT; r++)
                    if (d.cost[r] > 0) c.wanted[r] += std::max(0.f, (float)d.cost[r] - c.stock[r]);
                unaffordableNoted++;
            }
            continue;
        }
        int site = -1;
        float bestPriority = -1e9f;
        for (const settlements::Settlement& town : towns) {
            const int localSite = findSite(s, c, cands[k].type, town.centerTile);
            if (localSite < 0) continue;
            const float priority = settlementPriority(s, c, town, cands[k].type) + s.rng.f();
            if (priority > bestPriority) {
                bestPriority = priority;
                site = localSite;
            }
        }
        if (site < 0) site = findSite(s, c, cands[k].type);
        if (site < 0) continue;
        place(s, c.id, cands[k].type, site, false);
        break;
    }
}

// --------------------------------------------------------------------------- defenses
void updateDefenses(Sim& s, float dt) {
    Agents& A = s.ag;
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        Building& b = s.blds[bi];
        if (!b.alive || !b.done) continue;
        const BuildingDef& d = s.cfg.blds[b.type];
        if (d.defense <= 0 && d.heal <= 0) continue;
        Civ* c = s.civ(b.civ);
        if (!c) continue;
        float bx = (b.tile % s.map.w) + 0.5f, by = (b.tile / s.map.w) + 0.5f;
        if (d.defense > 0 && c->atWar) {
            int target = -1;
            float bd = 81.f;
            s.sh.query(bx, by, 9.f, [&](int i) {
                if (A.flags[i] & F_DEAD) return;
                if (!s.war[b.civ][A.civ[i]]) return;
                float dx = A.x[i] - bx, dy = A.y[i] - by, q = dx * dx + dy * dy;
                if (q < bd) { bd = q; target = i; }
            });
            if (target >= 0) {
                const float defense = d.defense *
                    std::max(1.0f, 1.0f + s.knowledge.modifier(c->id, "defense_strength"));
                A.hp[target] -= defense * dt * s.cfg.eras[c->equipTier].attack;
            }
        }
        if (d.heal > 0) {
            const float govHeal = s.cfg.govs[c->gov].healAura;
            if (govHeal > 0) {
                s.sh.query(bx, by, d.heal, [&](int i) {
                    if (A.flags[i] & F_DEAD) return;
                    if (A.civ[i] != b.civ) return;
                    float dx = A.x[i] - bx, dy = A.y[i] - by;
                    if (dx * dx + dy * dy > d.heal * d.heal) return;
                    A.hp[i] = std::min(s.cfg.races[A.race[i]].hp, A.hp[i] + 2.0f * govHeal * dt);
                    if (A.role[i] == ROLE_SOLDIER) A.buff[i] = std::max(A.buff[i], 0.6f);   // sĩ khí
                });
            }
        }
    }
}

}  // namespace buildsys
}  // namespace wb
