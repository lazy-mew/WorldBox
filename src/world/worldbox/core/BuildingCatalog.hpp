#pragma once

#include "core/Config.hpp"

namespace wb {

class BuildingCatalog {
public:
    static void populate(Config& config);

private:
    explicit BuildingCatalog(Config& config) : config_(config) {}

    BuildingDef& add(Bld id, const char* key, const char* name, BuildingCategory category);
    static void setCost(BuildingDef& building, int wood, int stone, int iron = 0,
                        int gold = 0, int diamond = 0, int gems = 0, int titanium = 0);

    void addHousing();
    void addProduction();
    void addStorage();
    void addAcademic();
    void addReligion();
    void addMilitary();
    void addAdministration();
    void addNaval();

    Config& config_;
};

}  // namespace wb
