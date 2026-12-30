#include <cstdio>
#include <memory>
#include <sstream>

#include "systems/AgentAI.hpp"
#include "systems/AnimalSystem.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/CivSystem.hpp"
#include "systems/SaveLoad.hpp"
#include "systems/SettlementSystem.hpp"
#include "systems/TerrainGen.hpp"

using namespace wb;

int main() {
    int failures = 0;
    auto check = [&](bool condition, const char* message) {
        if (!condition) {
            std::fprintf(stderr, "[FAIL] %s\n", message);
            ++failures;
        }
    };

    Tile wood;
    terrain::placeResource(wood, R_WOOD);
    wood.resourceHp = 1;
    check(terrain::consumeResource(wood), "exhausted wood should be removed");
    check(wood.resource == R_NONE && wood.resourceHp == 0,
          "exhausted wood should leave an empty tile");

    Tile mineral;
    terrain::placeResource(mineral, R_DIAMOND);
    mineral.resourceHp = 2;
    check(!terrain::consumeResource(mineral), "mineral should remain while it has HP");
    check(mineral.resource == R_DIAMOND && mineral.resourceHp == 1,
          "mineral HP should decrease by one per extraction");
    check(terrain::consumeResource(mineral), "exhausted mineral should be removed");
    check(mineral.resource == R_NONE && mineral.resourceHp == 0,
          "exhausted mineral should leave an empty tile");

    auto borderSim = std::make_unique<Sim>();
    borderSim->newWorld(31, 128, false);
    for (Tile& tile : borderSim->map.tiles) {
        tile = Tile{};
        tile.height = 10;
        tile.biome = B_PLAINS;
    }
    const int capitalTile = borderSim->map.idx(32, 32);
    const int borderCiv = civsys::foundAt(*borderSim, RACE_HUMAN, capitalTile, {});
    check(borderCiv > 0, "border test should found a kingdom");
    if (borderCiv > 0) {
        const int protectedTile = borderSim->map.idx(44, 32);
        const int outpostTile = borderSim->map.idx(48, 32);
        const int outpostSecondTile = borderSim->map.idx(49, 33);
        const int outpostExpansionTile = borderSim->map.idx(53, 32);
        check(borderSim->map.settlementOwner[protectedTile] == capitalTile,
              "capital settlement should claim its controlled territory");
        check(buildsys::place(*borderSim, borderCiv, BLD_HOUSE, outpostTile, true) >= 0,
              "first outpost building should be placed");
        check(buildsys::place(*borderSim, borderCiv, BLD_HOUSE, outpostSecondTile, true) >= 0,
              "second outpost building should be placed");
        check(borderSim->map.settlementOwner[protectedTile] == capitalTile,
              "new settlement must not take territory already claimed by the capital");
        check(borderSim->map.settlementOwner[outpostExpansionTile] == outpostTile,
              "new settlement should expand into uncontrolled territory it controls");

        buildsys::recomputeTerritory(*borderSim);
        check(borderSim->map.settlementOwner[protectedTile] == capitalTile,
              "recomputing kingdom territory must preserve existing settlement borders");
        check(borderSim->map.settlementOwner[outpostExpansionTile] == outpostTile,
              "recomputing kingdom territory must preserve the outpost border");

        std::stringstream saved(std::ios::in | std::ios::out | std::ios::binary);
        check(writeSim(*borderSim, saved), "settlement territories should be saveable");
        saved.seekg(0);
        auto restored = std::make_unique<Sim>();
        check(readSim(*restored, saved), "settlement territories should load from a save");
        check(restored->map.settlementOwner[protectedTile] == capitalTile &&
              restored->map.settlementOwner[outpostExpansionTile] == outpostTile,
              "save/load should preserve settlement territory owners");
    }

    Sim movement;
    movement.newWorld(41, 128, false);
    for (Tile& tile : movement.map.tiles) {
        tile = Tile{};
        tile.height = 10;
        tile.biome = B_PLAINS;
    }
    const int movementCiv = civsys::foundAt(movement, RACE_HUMAN, movement.map.idx(20, 20), {});
    check(movementCiv > 0, "movement test should found a kingdom");
    if (movementCiv > 0) {
        const int first = agentsys::spawn(movement, RACE_HUMAN, 30.5f, 30.5f, movementCiv, 20.0f);
        const int second = agentsys::spawn(movement, RACE_HUMAN, 30.5f, 30.5f, movementCiv, 20.0f);
        const int destination = movement.map.idx(36, 30);
        for (int agent : {first, second}) {
            movement.ag.path[agent].assign(1, destination);
            movement.ag.goal[agent] = destination;
            movement.ag.flags[agent] |= F_RL_CONTROLLED;
            movement.ag.controllerId[agent] = kMissionIdBase;
        }
        for (int tick = 0; tick < 100 &&
             (!movement.ag.path[first].empty() || !movement.ag.path[second].empty()); ++tick) {
            movement.sh.rebuild(movement.ag, movement.map.w, movement.map.h);
            agentsys::update(movement, 0.2f);
            ++movement.tickCount;
        }
        const float dx = movement.ag.x[first] - movement.ag.x[second];
        const float dy = movement.ag.y[first] - movement.ag.y[second];
        check(movement.ag.path[first].empty() && movement.ag.path[second].empty(),
              "moving residents should reach their shared destination");
        check(dx * dx + dy * dy >= 0.7f * 0.7f,
              "residents following the same route should keep visible spacing");
    }

    Sim collapseSim;
    collapseSim.newWorld(43, 128, false);
    for (Tile& tile : collapseSim.map.tiles) {
        tile = Tile{};
        tile.height = 10;
        tile.biome = B_PLAINS;
    }
    const int victorId = civsys::foundAt(collapseSim, RACE_HUMAN, collapseSim.map.idx(20, 20), {});
    const int defeatedId = civsys::foundAt(collapseSim, RACE_DWARF, collapseSim.map.idx(100, 100), {});
    check(victorId > 0 && defeatedId > 0, "collapse test should found two kingdoms");
    if (victorId > 0 && defeatedId > 0) {
        const int defeatedCapital = collapseSim.civs[defeatedId - 1].capital;
        Civ& defeated = collapseSim.civs[defeatedId - 1];
        defeated.atWar = true;
        defeated.warEnemy = static_cast<uint8_t>(victorId);
        collapseSim.war[defeatedId][victorId] = collapseSim.war[victorId][defeatedId] = 1;
        NavalShip ship;
        ship.civ = static_cast<uint8_t>(defeatedId);
        collapseSim.fleet.push_back(ship);
        Caravan caravan;
        caravan.from = static_cast<uint8_t>(defeatedId);
        caravan.to = static_cast<uint8_t>(victorId);
        collapseSim.caravans.push_back(caravan);

        civsys::collapse(collapseSim, defeated, "đã diệt vong");
        check(!defeated.alive, "collapsed kingdom should no longer be alive");
        check(std::none_of(collapseSim.blds.begin(), collapseSim.blds.end(), [&](const Building& building) {
            return building.alive && building.civ == defeatedId;
        }), "collapsed kingdom buildings should be removed even when annexed");
        check(std::none_of(collapseSim.map.tiles.begin(), collapseSim.map.tiles.end(), [&](const Tile& tile) {
            return tile.ownerCivId == defeatedId;
        }), "collapsed kingdom should leave no kingdom territory on the map");
        check(std::none_of(collapseSim.map.settlementOwner.begin(), collapseSim.map.settlementOwner.end(),
            [&](int owner) { return owner == defeatedCapital; }),
            "collapsed kingdom should leave no settlement borders on the map");
        check(collapseSim.fleet.empty() && collapseSim.caravans.empty(),
              "collapsed kingdom should leave no ships or caravans on the map");
    }

    Sim sim;
    sim.newWorld(17, 128, false);
    if (!sim.animals.empty()) {
        const Animal victim = sim.animals.front();
        sim.animals.assign(1, victim);
        sim.animalVel.assign(1, Flow{});
        check(animalsys::butcherNear(sim, victim.x, victim.y, 0.1f) == victim.kind,
              "butchering should find the animal at the cursor");
        check(sim.animals.empty(), "butchered animal should be removed from the world");
        check(sim.animalVel.empty(), "animal movement state should match the remaining animals");
    } else {
        check(false, "test world should contain an animal to butcher");
    }

    Sim greatland;
    Sim ring;
    greatland.newWorld(23, 128, false, WorldLayout::Greatland);
    ring.newWorld(23, 128, false, WorldLayout::Ring);
    int layoutDifferences = 0;
    for (int tile = 0; tile < greatland.map.count(); ++tile)
        layoutDifferences += greatland.map.tiles[tile].height != ring.map.tiles[tile].height;
    check(layoutDifferences > 0, "different world layouts should produce different terrain");

    Sim population;
    population.newWorld(17, 128, true, WorldLayout::Greatland, {{5, 0, 0, 0}});
    int humans = 0;
    int otherRaces = 0;
    for (int race : population.ag.race) {
        if (race == RACE_HUMAN) ++humans;
        else ++otherRaces;
    }
    check(humans == 5, "starting population should match the selected human count");
    check(otherRaces == 0, "races configured with zero starting population should not spawn");

    int foundingTile = -1;
    for (int tile = 0; tile < sim.map.count(); ++tile) {
        const Tile& land = sim.map.tiles[tile];
        if (land.height >= 2 && land.height <= 60 && land.biome != B_VOLCANIC &&
            land.resource == R_NONE && land.ownerCivId == 0 &&
            sim.map.bldAt[tile] < 0 && sim.map.fire[tile] == 0) {
            foundingTile = tile;
            break;
        }
    }
    check(foundingTile >= 0, "test world should contain an unclaimed founding site");
    if (foundingTile >= 0) {
        const int parentId = civsys::foundAt(sim, RACE_HUMAN, foundingTile, {});
        check(parentId > 0, "a kingdom should found on an unclaimed site");
        if (parentId > 0) {
            const int parentCapital = sim.civs[parentId - 1].capital;
            int houseTile = -1;
            const int cx = parentCapital % sim.map.w;
            const int cy = parentCapital / sim.map.w;
            for (int radius = 1; radius <= 5 && houseTile < 0; ++radius)
                for (int y = cy - radius; y <= cy + radius && houseTile < 0; ++y)
                    for (int x = cx - radius; x <= cx + radius && houseTile < 0; ++x) {
                        if (!sim.map.in(x, y)) continue;
                        const int tile = sim.map.idx(x, y);
                        if (sim.map.tiles[tile].ownerCivId == parentId &&
                            buildsys::canBuildAt(sim, sim.civs[parentId - 1], BLD_HOUSE, tile))
                            houseTile = tile;
                    }
            check(houseTile >= 0, "capital territory should contain a buildable site");
            if (houseTile >= 0) {
                check(civsys::foundAt(sim, RACE_HUMAN, houseTile, {}) == 0,
                      "a kingdom must not found its capital in another kingdom's territory");
                const int house = buildsys::place(sim, parentId, BLD_HOUSE, houseTile, true);
                check(house >= 0, "parent kingdom should be able to build a house in its territory");
                if (house >= 0) {
                    const float x = houseTile % sim.map.w + 0.5f;
                    const float y = houseTile / sim.map.w + 0.5f;
                    for (int i = 0; i < 3; ++i)
                        agentsys::spawn(sim, RACE_HUMAN, x, y, parentId, 20.f);
                    const int childId = civsys::secede(sim, parentId, houseTile, 4.f, false);
                    check(childId > 0, "a village with residents should be able to secede");
                    if (childId > 0) {
                        sim.civs[childId - 1].capital = parentCapital;
                        buildsys::recount(sim);
                        check(sim.civs[childId - 1].capital == houseTile,
                              "a kingdom must not retain another kingdom's capital building");
                        buildsys::recomputeTerritory(sim);
                        check(sim.map.tiles[houseTile].ownerCivId == childId,
                              "a kingdom's capital building tile must belong to that kingdom");
                    }
                }
            }
        }
    }

    return failures == 0 ? 0 : 1;
}
