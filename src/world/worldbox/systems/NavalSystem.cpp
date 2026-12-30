#include "systems/NavalSystem.hpp"

#include <algorithm>
#include <cmath>

#include "systems/BuildSystem.hpp"
#include "systems/Sim.hpp"

namespace wb {
namespace naval {
namespace {

bool isPort(uint8_t type) {
    return type == BLD_HARBOR || type == BLD_NAVAL_ACADEMY || type == BLD_SHIPYARD;
}

int seaAccess(const Sim& sim, int landTile) {
    const int x = landTile % sim.map.w, y = landTile / sim.map.w;
    for (int radius = 1; radius <= 2; ++radius)
        for (int dy = -radius; dy <= radius; ++dy)
            for (int dx = -radius; dx <= radius; ++dx) {
                if (std::abs(dx) + std::abs(dy) != radius) continue;
                const int nx = x + dx, ny = y + dy;
                if (sim.map.in(nx, ny) && sim.map.at(nx, ny).height < 0)
                    return sim.map.idx(nx, ny);
            }
    return -1;
}

int portFor(const Sim& sim, int civId) {
    for (const Building& building : sim.blds)
        if (building.alive && building.done && building.civ == civId && building.type == BLD_SHIPYARD)
            return building.tile;
    for (const Building& building : sim.blds)
        if (building.alive && building.done && building.civ == civId && isPort(building.type))
            return building.tile;
    return -1;
}

bool findTarget(Sim& sim, NavalShip& ship) {
    const Civ* owner = sim.civ(ship.civ);
    if (!owner || !owner->alive || !owner->atWar) return false;
    int bestPort = -1, bestCiv = 0, bestAccess = -1;
    float bestDistance = 1e30f;
    for (const Building& building : sim.blds) {
        if (!building.alive || !building.done || !isPort(building.type) ||
            !sim.war[ship.civ][building.civ]) continue;
        const int access = seaAccess(sim, building.tile);
        if (access < 0) continue;
        const float dx = (float)(access % sim.map.w) - ship.x;
        const float dy = (float)(access / sim.map.w) - ship.y;
        const float distance = dx * dx + dy * dy;
        if (distance < bestDistance) {
            bestDistance = distance;
            bestPort = building.tile;
            bestCiv = building.civ;
            bestAccess = access;
        }
    }
    if (bestPort < 0) return false;
    sim.paths.budget = 30000;
    if (!sim.paths.astar(sim.map, sim.tileOf(ship.x, ship.y), bestAccess,
                         PM_SEA, 1.0f, 30000, ship.path)) return false;
    ship.targetTile = bestPort;
    ship.targetCiv = bestCiv;
    return true;
}

void trainShips(Sim& sim) {
    for (Civ& civ : sim.civs) {
        if (!civ.alive || civ.pop < 25 || civ.bcount[BLD_NAVAL_ACADEMY] == 0 ||
            civ.bcount[BLD_SHIPYARD] == 0) continue;
        const int maritime = sim.knowledge.level(civ.id, knowledge::Domain::Maritime);
        if (maritime < 1) continue;

        int fleetSize = 0;
        for (const NavalShip& ship : sim.fleet) fleetSize += ship.civ == civ.id && ship.hp > 0;
        const int limit = std::min(6, 1 + civ.pop / 100);
        if (fleetSize >= limit) continue;

        const int shipyard = portFor(sim, civ.id);
        if (shipyard < 0) continue;
        const int access = seaAccess(sim, shipyard);
        if (access < 0) continue;
        const int tier = std::min({(int)civ.era, maritime, kEraCount - 1});
        const float woodCost = 18.f + tier * 5.f;
        const float ironCost = 2.f + tier * 2.f;
        if (civ.stock[R_WOOD] < woodCost || civ.stock[R_IRON] < ironCost) continue;

        civ.stock[R_WOOD] -= woodCost;
        civ.stock[R_IRON] -= ironCost;
        NavalShip ship;
        ship.x = access % sim.map.w + 0.5f;
        ship.y = access / sim.map.w + 0.5f;
        ship.civ = civ.id;
        ship.tier = (uint8_t)tier;
        ship.hp = 100.f + tier * 25.f;
        sim.fleet.push_back(std::move(ship));
    }
}

void sail(NavalShip& ship, Sim& sim, float dt) {
    if (ship.path.empty()) return;
    const float speed = (4.5f + ship.tier * 0.35f) * dt;
    float remaining = speed;
    while (remaining > 0 && !ship.path.empty()) {
        const int next = ship.path.back();
        if (next < 0 || next >= sim.map.count() || sim.map.tiles[next].height >= 0) {
            ship.path.clear();
            ship.targetCiv = 0;
            ship.targetTile = -1;
            return;
        }
        const float tx = next % sim.map.w + 0.5f, ty = next / sim.map.w + 0.5f;
        const float dx = tx - ship.x, dy = ty - ship.y, distance = std::sqrt(dx * dx + dy * dy);
        if (distance <= remaining) {
            ship.x = tx; ship.y = ty;
            ship.path.pop_back();
            remaining -= distance;
        } else {
            ship.x += dx / distance * remaining;
            ship.y += dy / distance * remaining;
            remaining = 0;
        }
    }
}

void attackPort(NavalShip& ship, Sim& sim, float dt) {
    if (ship.targetTile < 0 || ship.targetTile >= sim.map.count()) return;
    const int buildingIndex = sim.map.bldAt[ship.targetTile];
    if (buildingIndex < 0 || buildingIndex >= (int)sim.blds.size()) {
        ship.targetCiv = 0;
        ship.targetTile = -1;
        return;
    }
    Building& target = sim.blds[buildingIndex];
    if (!target.alive || target.civ != ship.targetCiv || !sim.war[ship.civ][target.civ]) {
        ship.targetCiv = 0;
        ship.targetTile = -1;
        return;
    }
    const float dx = ship.x - (target.tile % sim.map.w + 0.5f);
    const float dy = ship.y - (target.tile / sim.map.w + 0.5f);
    if (dx * dx + dy * dy > 16.f) return;
    ship.cooldown -= dt;
    if (ship.cooldown > 0) return;
    target.hp -= (6.f + ship.tier * 2.f) * 1.5f;
    ship.cooldown = 1.5f;
    if (target.hp <= 0) buildsys::destroy(sim, buildingIndex, ship.civ);
}

bool attackEnemyShip(NavalShip& ship, Sim& sim, float dt) {
    if (ship.civ == 0 || !sim.civ(ship.civ) || !sim.civ(ship.civ)->atWar) return false;
    NavalShip* target = nullptr;
    float bestDistance = 25.f;
    for (NavalShip& candidate : sim.fleet) {
        if (&candidate == &ship || candidate.hp <= 0 ||
            !sim.war[ship.civ][candidate.civ]) continue;
        const float dx = ship.x - candidate.x, dy = ship.y - candidate.y;
        const float distance = dx * dx + dy * dy;
        if (distance < bestDistance) {
            target = &candidate;
            bestDistance = distance;
        }
    }
    if (!target) return false;

    ship.path.clear();
    ship.targetCiv = 0;
    ship.targetTile = -1;
    ship.cooldown -= dt;
    if (ship.cooldown <= 0) {
        target->hp -= 12.f + ship.tier * 4.f;
        ship.cooldown = 1.2f;
    }
    return true;
}

}  // namespace

void update(Sim& sim, float dt) {
    sim.tNaval += dt;
    if (sim.tNaval >= 30.f) {
        sim.tNaval -= 30.f;
        trainShips(sim);
    }
    for (size_t i = 0; i < sim.fleet.size();) {
        NavalShip& ship = sim.fleet[i];
        if (ship.hp <= 0) {
            sim.fleet.erase(sim.fleet.begin() + i);
            continue;
        }
        const Civ* owner = sim.civ(ship.civ);
        if (!owner || !owner->alive) {
            sim.fleet.erase(sim.fleet.begin() + i);
            continue;
        }
        if (!owner->atWar) {
            ship.path.clear();
            ship.targetCiv = 0;
            ship.targetTile = -1;
        } else if (attackEnemyShip(ship, sim, dt)) {
            ++i;
            continue;
        } else if (ship.targetCiv == 0 && !findTarget(sim, ship)) {
            ++i;
            continue;
        }
        sail(ship, sim, dt);
        if (ship.path.empty() && ship.targetCiv != 0) attackPort(ship, sim, dt);
        ++i;
    }
}

float fleetPower(const Sim& sim, int civId) {
    float power = 0;
    for (const NavalShip& ship : sim.fleet)
        if (ship.civ == civId && ship.hp > 0)
            power += (sim.cfg.eras[std::min((int)ship.tier, kEraCount - 1)].attack + 1.f) * 2.f;
    return power;
}

}  // namespace naval
}  // namespace wb
