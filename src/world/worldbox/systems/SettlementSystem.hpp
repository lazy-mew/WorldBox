#pragma once

#include <string>
#include <vector>

#include "systems/Sim.hpp"

namespace wb {
namespace settlements {

struct Settlement {
    int civId = 0;
    int id = -1;
    int centerTile = -1;
    int anchorTile = -1;
    bool capital = false;
    int population = 0;
    int soldiers = 0;
    std::string name;
    std::vector<int> buildings;
};

std::vector<Settlement> collect(const Sim& sim, int civId);
int atTile(const Sim& sim, int civId, int tile, const std::vector<Settlement>& towns);
void claimBuildingTerritory(Sim& sim, int buildingIndex);
void recomputeTerritories(Sim& sim);

}  // namespace settlements
}  // namespace wb
