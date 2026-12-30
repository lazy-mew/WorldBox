#include "core/BuildingCatalog.hpp"

namespace wb {

BuildingDef& BuildingCatalog::add(Bld id, const char* key, const char* name, BuildingCategory category) {
    BuildingDef& building = config_.blds[id];
    building.id = id;
    building.key = key;
    building.name = name;
    building.category = category;
    return building;
}

void BuildingCatalog::setCost(BuildingDef& building, int wood, int stone, int iron,
                              int gold, int diamond, int gems, int titanium) {
    building.cost = {{0, wood, stone, gold, iron, diamond, gems, titanium}};
}

void BuildingCatalog::addHousing() {
    auto& building = add(BLD_HOUSE, "house", "Nhà ở", BuildingCategory::Housing);
    setCost(building, 8, 0);
    building.work = 12; building.housing = 4; building.claim = 5; building.hp = 80; building.score = 100;
    building.workerCapacity = 10;
}

void BuildingCatalog::addProduction() {
    auto& farm = add(BLD_FARM, "farm", "Ruộng", BuildingCategory::Production);
    setCost(farm, 6, 0);
    farm.work = 10; farm.claim = 3; farm.hp = 40; farm.food = 0.55f; farm.score = 90;
    farm.workerCapacity = 8;

    auto& workshop = add(BLD_WORKSHOP, "workshop", "Xưởng chế tạo vũ khí", BuildingCategory::Production);
    setCost(workshop, 15, 15);
    workshop.work = 28; workshop.minEra = 1; workshop.minPop = 20; workshop.perPop = 60;
    workshop.craft = 1.0f; workshop.hp = 150; workshop.claim = 5; workshop.score = 55;
    workshop.workerCapacity = 12;

    auto& terrace = add(BLD_TERRACE, "terrace", "Ruộng bậc thang", BuildingCategory::Production);
    setCost(terrace, 10, 6);
    terrace.work = 16; terrace.minEra = 1; terrace.gov = GOV_FEUDAL;
    terrace.hp = 60; terrace.food = 1.0f; terrace.claim = 3; terrace.score = 95;
    terrace.workerCapacity = 8;

    auto& foundry = add(BLD_FOUNDRY, "foundry", "Lò rèn lớn", BuildingCategory::Production);
    setCost(foundry, 20, 30, 30);
    foundry.work = 50; foundry.minEra = 2; foundry.gov = GOV_REPUBLIC; foundry.minPop = 50;
    foundry.maxN = 2; foundry.craft = 2.0f; foundry.hp = 260; foundry.claim = 5; foundry.score = 56;
    foundry.workerCapacity = 12;
}

void BuildingCatalog::addStorage() {
    auto& storage = add(BLD_STORAGE, "storage", "Kho chứa", BuildingCategory::Storage);
    setCost(storage, 14, 0);
    storage.work = 16; storage.claim = 4; storage.hp = 120; storage.dropoff = true;
    storage.perPop = 60; storage.score = 60;
    storage.workerCapacity = 12;

    auto& market = add(BLD_MARKET, "market", "Chợ", BuildingCategory::Storage);
    setCost(market, 20, 8);
    market.work = 20; market.minEra = 1; market.minPop = 25; market.perPop = 80;
    market.trade = 1.0f; market.market = true; market.hp = 90; market.claim = 4; market.score = 45;
    market.workerCapacity = 15;

    auto& grandMarket = add(BLD_GRANDMARKET, "grandmarket", "Chợ lớn", BuildingCategory::Storage);
    setCost(grandMarket, 30, 30, 0, 10);
    grandMarket.work = 40; grandMarket.minEra = 2; grandMarket.gov = GOV_MONARCHY;
    grandMarket.minPop = 40; grandMarket.perPop = 120; grandMarket.trade = 2.2f;
    grandMarket.market = true; grandMarket.hp = 200; grandMarket.claim = 7; grandMarket.score = 47;
    grandMarket.workerCapacity = 20;

    auto& harbor = add(BLD_HARBOR, "harbor", "Bến cảng", BuildingCategory::Storage);
    setCost(harbor, 40, 10);
    harbor.work = 40; harbor.minEra = 1; harbor.gov = GOV_MONARCHY; harbor.minPop = 30;
    harbor.maxN = 2; harbor.trade = 1.3f; harbor.market = true; harbor.harbor = true;
    harbor.hp = 200; harbor.claim = 6; harbor.score = 44;
    harbor.workerCapacity = 15;
}

void BuildingCatalog::addAcademic() {
    auto& research = add(BLD_RESEARCH, "research", "Viện nghiên cứu", BuildingCategory::Academic);
    setCost(research, 20, 20);
    research.work = 30; research.minEra = 1; research.minPop = 15; research.perPop = 45;
    research.research = 1.0f; research.hp = 160; research.claim = 5; research.score = 70;
    research.workerCapacity = 15;

    auto& school = add(BLD_SCHOOL, "school", "Trường học", BuildingCategory::Academic);
    setCost(school, 20, 25);
    school.work = 30; school.minEra = 1; school.gov = GOV_MONARCHY; school.minPop = 25;
    school.perPop = 50; school.research = 0.7f; school.stab = 2; school.hp = 160;
    school.claim = 5; school.score = 52;
    school.workerCapacity = 15;

    auto& academy = add(BLD_ACADEMY, "academy", "Viện hàn lâm", BuildingCategory::Academic);
    setCost(academy, 30, 40, 0, 10);
    academy.work = 50; academy.minEra = 2; academy.gov = GOV_REPUBLIC; academy.minPop = 40;
    academy.perPop = 60; academy.research = 2.0f; academy.hp = 220; academy.claim = 6; academy.score = 72;
    academy.workerCapacity = 20;
}

void BuildingCatalog::addReligion() {
    auto& temple = add(BLD_TEMPLE, "temple", "Đền thờ", BuildingCategory::Religion);
    setCost(temple, 20, 25);
    temple.work = 50; temple.minEra = 1; temple.gov = GOV_TRIBAL; temple.minPop = 20;
    temple.perPop = 100; temple.stab = 8; temple.heal = 9; temple.research = 0.5f;
    temple.hp = 240; temple.claim = 9; temple.claimStr = 2; temple.score = 60;
    temple.workerCapacity = 15;

    auto& monolith = add(BLD_MONOLITH, "monolith", "Đài tưởng niệm", BuildingCategory::Religion);
    setCost(monolith, 0, 40);
    monolith.work = 60; monolith.minEra = 1; monolith.gov = GOV_TRIBAL; monolith.minPop = 40;
    monolith.maxN = 1; monolith.stab = 10; monolith.heal = 7; monolith.research = 0.3f;
    monolith.hp = 500; monolith.claim = 10; monolith.claimStr = 2; monolith.score = 42;
    monolith.workerCapacity = 15;

    auto& ritualTent = add(BLD_RITUALTENT, "ritualtent", "Lều tế lễ", BuildingCategory::Religion);
    setCost(ritualTent, 15, 0);
    ritualTent.work = 16; ritualTent.gov = GOV_TRIBAL; ritualTent.minPop = 12; ritualTent.perPop = 60;
    ritualTent.stab = 3; ritualTent.heal = 6; ritualTent.hp = 70; ritualTent.claim = 4; ritualTent.score = 58;
    ritualTent.workerCapacity = 10;
}

void BuildingCatalog::addMilitary() {
    auto& garrison = add(BLD_GARRISON, "garrison", "Đồn lính", BuildingCategory::Military);
    setCost(garrison, 18, 6);
    garrison.work = 24; garrison.minPop = 18; garrison.perPop = 40; garrison.train = 1.0f;
    garrison.housing = 2; garrison.hp = 150; garrison.claim = 6; garrison.score = 50;
    garrison.workerCapacity = 20;

    auto& castle = add(BLD_CASTLE, "castle", "Lâu đài", BuildingCategory::Military);
    setCost(castle, 30, 60, 20);
    castle.work = 80; castle.minEra = 1; castle.gov = GOV_FEUDAL; castle.minPop = 40;
    castle.perPop = 120; castle.hp = 900; castle.claim = 18; castle.claimStr = 3;
    castle.defense = 8; castle.train = 2; castle.stab = 6; castle.housing = 8; castle.research = 0.2f;
    castle.score = 48; castle.workerCapacity = 40;

    auto& watchtower = add(BLD_WATCHTOWER, "watchtower", "Tháp canh", BuildingCategory::Military);
    setCost(watchtower, 10, 20);
    watchtower.work = 24; watchtower.minEra = 1; watchtower.gov = GOV_FEUDAL;
    watchtower.minPop = 25; watchtower.perPop = 30; watchtower.hp = 220; watchtower.claim = 8;
    watchtower.defense = 5; watchtower.score = 40; watchtower.workerCapacity = 15;

    auto& barracks = add(BLD_BARRACKS, "barracks", "Doanh trại", BuildingCategory::Military);
    setCost(barracks, 25, 15);
    barracks.work = 36; barracks.minEra = 1; barracks.gov = GOV_FEUDAL; barracks.minPop = 30;
    barracks.perPop = 60; barracks.train = 3; barracks.hp = 260; barracks.claim = 6;
    barracks.housing = 4; barracks.score = 50; barracks.workerCapacity = 30;

    auto& archeryRange = add(BLD_ARCHERY_RANGE, "archery_range", "Trường bắn cung", BuildingCategory::Military);
    setCost(archeryRange, 20, 15);
    archeryRange.work = 28; archeryRange.minEra = 1; archeryRange.minPop = 22;
    archeryRange.perPop = 80; archeryRange.hp = 150; archeryRange.claim = 6;
    archeryRange.train = 1.0f; archeryRange.score = 48; archeryRange.workerCapacity = 18;

    auto& stable = add(BLD_STABLE, "stable", "Chuồng ngựa", BuildingCategory::Military);
    setCost(stable, 25, 10, 5);
    stable.work = 36; stable.minEra = 1; stable.minPop = 28; stable.perPop = 100;
    stable.train = 1.5f; stable.housing = 2; stable.hp = 180; stable.claim = 6;
    stable.score = 47; stable.workerCapacity = 20;
}

void BuildingCatalog::addAdministration() {
    auto& townHall = add(BLD_TOWNHALL, "townhall", "Trung tâm", BuildingCategory::Administration);
    setCost(townHall, 0, 0);
    townHall.work = 2; townHall.housing = 4; townHall.claim = 12; townHall.claimStr = 2;
    townHall.hp = 400; townHall.stab = 5; townHall.dropoff = true; townHall.maxN = 1;
    townHall.score = 0; townHall.workerCapacity = 20;

    auto& parliament = add(BLD_PARLIAMENT, "parliament", "Tòa Quốc hội", BuildingCategory::Administration);
    setCost(parliament, 30, 70, 0, 20);
    parliament.work = 90; parliament.minEra = 3; parliament.gov = GOV_MONARCHY;
    parliament.minPop = 60; parliament.maxN = 1; parliament.hp = 600; parliament.claim = 16;
    parliament.claimStr = 3; parliament.stab = 15; parliament.research = 0.3f;
    parliament.score = 46; parliament.workerCapacity = 25;

    auto& plaza = add(BLD_PLAZA, "plaza", "Quảng trường", BuildingCategory::Administration);
    setCost(plaza, 20, 30);
    plaza.work = 36; plaza.minEra = 1; plaza.gov = GOV_REPUBLIC; plaza.minPop = 30;
    plaza.perPop = 150; plaza.stab = 8; plaza.trade = 0.6f; plaza.market = true;
    plaza.hp = 200; plaza.claim = 10; plaza.claimStr = 2; plaza.score = 48; plaza.workerCapacity = 25;
}

void BuildingCatalog::addNaval() {
    auto& academy = add(BLD_NAVAL_ACADEMY, "naval_academy", "Học viện hải quân", BuildingCategory::Military);
    setCost(academy, 30, 25, 8);
    academy.work = 48; academy.minEra = 1; academy.minPop = 30; academy.perPop = 100;
    academy.navalTraining = 1.0f; academy.hp = 260; academy.claim = 7; academy.score = 54;
    academy.harbor = true; academy.workerCapacity = 24;

    auto& shipyard = add(BLD_SHIPYARD, "shipyard", "Xưởng đóng tàu", BuildingCategory::Production);
    setCost(shipyard, 40, 15, 10);
    shipyard.work = 44; shipyard.minEra = 1; shipyard.minPop = 25; shipyard.perPop = 100;
    shipyard.navalTraining = 1.0f; shipyard.hp = 240; shipyard.claim = 7; shipyard.score = 52;
    shipyard.harbor = true; shipyard.workerCapacity = 22;
}

void BuildingCatalog::populate(Config& config) {
    BuildingCatalog catalog(config);
    catalog.addHousing();
    catalog.addProduction();
    catalog.addStorage();
    catalog.addAcademic();
    catalog.addReligion();
    catalog.addMilitary();
    catalog.addAdministration();
    catalog.addNaval();
}

}  // namespace wb
