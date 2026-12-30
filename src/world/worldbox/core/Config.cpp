#include "core/Config.hpp"

#include <fstream>

#include "core/BuildingCatalog.hpp"
#include "json.hpp"

namespace wb {

const char* kResNames[R_COUNT] = {
    "Trống", "Gỗ", "Đá", "Vàng", "Sắt thô", "Kim cương", "Đá quý", "Titanium",
    "Thịt", "Sữa", "Xương", "Kim loại tinh luyện", "Cát", "Lúa"
};
const char* kBiomeNames[B_COUNT] = {"Nước", "Đất thường", "Đá lửa", "Sa mạc", "Rừng nhiệt đới", "Băng giá", "Núi"};

const char* buildingCategoryName(BuildingCategory category) {
    switch (category) {
        case BuildingCategory::Housing: return "housing";
        case BuildingCategory::Production: return "production";
        case BuildingCategory::Storage: return "storage";
        case BuildingCategory::Academic: return "academic";
        case BuildingCategory::Religion: return "religion";
        case BuildingCategory::Military: return "military";
        case BuildingCategory::Administration: return "administration";
        case BuildingCategory::None: return "none";
    }
    return "none";
}

bool parseBuildingCategory(const std::string& name, BuildingCategory& category) {
    if (name == "housing") category = BuildingCategory::Housing;
    else if (name == "production") category = BuildingCategory::Production;
    else if (name == "storage") category = BuildingCategory::Storage;
    else if (name == "academic") category = BuildingCategory::Academic;
    else if (name == "religion") category = BuildingCategory::Religion;
    else if (name == "military") category = BuildingCategory::Military;
    else if (name == "administration") category = BuildingCategory::Administration;
    else if (name == "none") category = BuildingCategory::None;
    else return false;
    return true;
}

Config Config::defaults() {
    Config c;

    // ------------------------------------------------------------------ Chủng tộc
    {
        RaceDef& r = c.races[RACE_HUMAN];
        r.key = "human"; r.name = "Người";
        r.hp = 100; r.attack = 10; r.speed = 2.4f; r.birth = 1.2f;        // sinh sản +20%
        r.intel = 0.75f; r.research = 1.25f; r.lifespan = 70;             // nghiên cứu nhanh nhất
        r.biomeBirth = {{0, 1.25f, 0.5f, 0.8f, 0.9f, 0.9f, 0.7f}};        // hợp Đất thường nhất
        r.affinity = {{10, 5, -15, 10}};
        r.color = {235, 190, 120};
    }
    {
        RaceDef& r = c.races[RACE_ELF];
        r.key = "elf"; r.name = "Yêu tinh";
        r.hp = 85; r.attack = 9; r.speed = 3.0f; r.birth = 0.9f;          // nhanh +25%
        r.woodMul = 1.3f; r.mineMul = 0.8f; r.intel = 0.92f; r.research = 1.1f; r.lifespan = 160;
        r.plantsTrees = true;
        r.biomeBirth = {{0, 1.0f, 0.4f, 0.6f, 1.25f, 0.9f, 0.6f}};
        r.affinity = {{5, 15, -25, -10}};
        r.color = {120, 235, 150};
    }
    {
        RaceDef& r = c.races[RACE_ORC];
        r.key = "orc"; r.name = "Orc";
        r.hp = 130; r.attack = 13; r.speed = 2.4f; r.birth = 1.0f;        // máu & sát thương +30%
        r.woodMul = 0.9f; r.intel = 0.35f; r.research = 0.7f; r.lifespan = 55;
        r.heatResist = true;
        r.biomeBirth = {{0, 0.9f, 1.2f, 1.2f, 0.8f, 0.8f, 0.8f}};
        r.affinity = {{-15, -25, 5, -15}};
        r.color = {120, 170, 70};
    }
    {
        RaceDef& r = c.races[RACE_DWARF];
        r.key = "dwarf"; r.name = "Người lùn";
        r.hp = 110; r.attack = 10; r.speed = 1.9f; r.birth = 0.8f;        // chậm hơn
        r.woodMul = 0.9f; r.mineMul = 1.5f; r.buildMul = 1.1f; r.durability = 1.5f;  // đào nhanh 1.5x, công trình bền
        r.intel = 0.65f; r.research = 1.0f; r.lifespan = 130;
        r.biomeBirth = {{0, 1.0f, 0.7f, 0.6f, 0.7f, 0.9f, 1.2f}};
        r.affinity = {{10, -10, -15, 10}};
        r.color = {230, 110, 90};
    }

    // ------------------------------------------------------------------ Chế độ chính trị
    {
        GovDef& g = c.govs[GOV_TRIBAL];
        g.key = "tribal"; g.name = "Thần quyền / Bộ lạc"; g.title = "Bộ lạc";
        g.soldierRatio = 0.10f; g.recruit = 1.0f; g.tax = 0.3f; g.stability = 62;     // đoàn kết cực cao
        g.trade = 0.8f; g.research = 0.8f; g.civilWar = 0.0f; g.healAura = 1.0f;
    }
    {
        GovDef& g = c.govs[GOV_FEUDAL];
        g.key = "feudal"; g.name = "Phong kiến"; g.title = "Vương quốc";
        g.soldierRatio = 0.20f; g.recruit = 1.25f; g.tax = 1.8f; g.stability = 38;    // lính +25%, thuế cao, dễ ly khai
        g.trade = 0.9f; g.research = 0.9f; g.civilWar = 1.0f;
    }
    {
        GovDef& g = c.govs[GOV_MONARCHY];
        g.key = "monarchy"; g.name = "Quân chủ lập hiến"; g.title = "Vương quốc Lập hiến";
        g.soldierRatio = 0.11f; g.recruit = 1.0f; g.tax = 1.0f; g.stability = 76;
        g.trade = 1.3f; g.research = 1.0f; g.civilWar = 0.1f;
    }
    {
        GovDef& g = c.govs[GOV_REPUBLIC];
        g.key = "republic"; g.name = "Cộng hòa"; g.title = "Cộng hòa";
        g.soldierRatio = 0.10f; g.recruit = 1.0f; g.tax = 0.9f; g.stability = 62;
        g.trade = 1.0f; g.research = 1.3f; g.mineHigh = 1.3f; g.civilWar = 0.25f; g.electionYears = 10;
    }

    // ------------------------------------------------------------------ Kỷ nguyên
    //                       tên          điểm  vật liệu  needRate  atk   def  chất liệu
    c.eras[0] = {"Kỷ nguyên Gỗ",       0,    0,   0.0f, 1.00f, 1.00f, R_WOOD};
    c.eras[1] = {"Kỷ nguyên Đá",     180,   25,   0.0f, 1.15f, 1.10f, R_STONE};
    c.eras[2] = {"Kỷ nguyên Sắt",    420,   35,   0.5f, 1.50f, 1.40f, R_IRON};
    c.eras[3] = {"Kỷ nguyên Vàng",   900,   35,   0.8f, 1.80f, 1.70f, R_GOLD};
    c.eras[4] = {"Kỷ nguyên Kim cương", 1550, 45, 1.2f, 2.40f, 2.20f, R_DIAMOND};
    c.eras[5] = {"Kỷ nguyên Titanium", 2550, 55, 1.5f, 3.40f, 3.00f, R_TITANIUM};

    BuildingCatalog::populate(c);

    return c;
}

// ============================================================== JSON
using nlohmann::json;

static json rgbToJson(const RGB& c) { return json::array({c.r, c.g, c.b}); }
static RGB rgbFromJson(const json& j, RGB def) {
    if (j.is_array() && j.size() == 3) return RGB{(uint8_t)j[0].get<int>(), (uint8_t)j[1].get<int>(), (uint8_t)j[2].get<int>()};
    return def;
}

bool Config::saveFile(const std::string& path) const {
    json j;
    j["mapSize"] = mapSize;
    j["ticksPerSecond"] = ticksPerSecond;
    j["yearSeconds"] = yearSeconds;
    for (const auto& r : races) {
        json o;
        o["name"] = r.name; o["hp"] = r.hp; o["attack"] = r.attack; o["speed"] = r.speed; o["birth"] = r.birth;
        o["woodMul"] = r.woodMul; o["mineMul"] = r.mineMul; o["buildMul"] = r.buildMul; o["durability"] = r.durability;
        o["intel"] = r.intel; o["research"] = r.research; o["lifespan"] = r.lifespan;
        o["heatResist"] = r.heatResist; o["plantsTrees"] = r.plantsTrees;
        o["biomeBirth"] = r.biomeBirth; o["affinity"] = r.affinity; o["color"] = rgbToJson(r.color);
        j["races"][r.key] = o;
    }
    for (const auto& g : govs) {
        json o;
        o["name"] = g.name; o["title"] = g.title; o["soldierRatio"] = g.soldierRatio; o["recruit"] = g.recruit;
        o["tax"] = g.tax; o["stability"] = g.stability; o["trade"] = g.trade; o["research"] = g.research;
        o["mineHigh"] = g.mineHigh; o["civilWar"] = g.civilWar; o["healAura"] = g.healAura; o["electionYears"] = g.electionYears;
        j["governments"][g.key] = o;
    }
    for (const auto& b : blds) {
        if (b.id == BLD_NONE) continue;
        json o;
        o["name"] = b.name; o["category"] = buildingCategoryName(b.category); o["cost"] = b.cost;
        o["work"] = b.work; o["workerCapacity"] = b.workerCapacity; o["housing"] = b.housing; o["claim"] = b.claim;
        o["claimStr"] = b.claimStr; o["minEra"] = b.minEra; o["gov"] = b.gov; o["minPop"] = b.minPop;
        o["perPop"] = b.perPop; o["maxN"] = b.maxN; o["hp"] = b.hp; o["food"] = b.food; o["research"] = b.research;
        o["stab"] = b.stab; o["craft"] = b.craft; o["trade"] = b.trade; o["heal"] = b.heal; o["defense"] = b.defense;
        o["train"] = b.train; o["navalTraining"] = b.navalTraining; o["dropoff"] = b.dropoff;
        o["harbor"] = b.harbor; o["market"] = b.market; o["score"] = b.score;
        j["buildings"][b.key] = o;
    }
    for (int i = 0; i < kEraCount; i++) {
        const auto& e = eras[i];
        json o;
        o["name"] = e.name; o["points"] = e.points; o["materialCost"] = e.materialCost; o["needRate"] = e.needRate;
        o["attack"] = e.attack; o["defense"] = e.defense; o["material"] = e.material;
        j["eras"].push_back(o);
    }
    std::ofstream f(path);
    if (!f) return false;
    f << j.dump(2);
    return true;
}

bool Config::loadFile(const std::string& path) {
    std::ifstream f(path);
    if (!f) return false;
    json j = json::parse(f, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return false;

    mapSize = j.value("mapSize", mapSize);
    ticksPerSecond = j.value("ticksPerSecond", ticksPerSecond);
    yearSeconds = j.value("yearSeconds", yearSeconds);

    if (j.contains("races")) {
        for (auto& r : races) {
            if (!j["races"].contains(r.key)) continue;
            const json& o = j["races"][r.key];
            r.name = o.value("name", r.name); r.hp = o.value("hp", r.hp); r.attack = o.value("attack", r.attack);
            r.speed = o.value("speed", r.speed); r.birth = o.value("birth", r.birth);
            r.woodMul = o.value("woodMul", r.woodMul); r.mineMul = o.value("mineMul", r.mineMul);
            r.buildMul = o.value("buildMul", r.buildMul); r.durability = o.value("durability", r.durability);
            r.intel = o.value("intel", r.intel); r.research = o.value("research", r.research);
            r.lifespan = o.value("lifespan", r.lifespan); r.heatResist = o.value("heatResist", r.heatResist);
            r.plantsTrees = o.value("plantsTrees", r.plantsTrees);
            if (o.contains("biomeBirth") && o["biomeBirth"].size() == B_COUNT) r.biomeBirth = o["biomeBirth"].get<std::array<float, B_COUNT>>();
            if (o.contains("affinity") && o["affinity"].size() == RACE_COUNT) r.affinity = o["affinity"].get<std::array<float, RACE_COUNT>>();
            if (o.contains("color")) r.color = rgbFromJson(o["color"], r.color);
        }
    }
    if (j.contains("governments")) {
        for (auto& g : govs) {
            if (!j["governments"].contains(g.key)) continue;
            const json& o = j["governments"][g.key];
            g.name = o.value("name", g.name); g.title = o.value("title", g.title);
            g.soldierRatio = o.value("soldierRatio", g.soldierRatio); g.recruit = o.value("recruit", g.recruit);
            g.tax = o.value("tax", g.tax); g.stability = o.value("stability", g.stability);
            g.trade = o.value("trade", g.trade); g.research = o.value("research", g.research);
            g.mineHigh = o.value("mineHigh", g.mineHigh); g.civilWar = o.value("civilWar", g.civilWar);
            g.healAura = o.value("healAura", g.healAura); g.electionYears = o.value("electionYears", g.electionYears);
        }
    }
    if (j.contains("buildings")) {
        for (auto& b : blds) {
            if (b.id == BLD_NONE || !j["buildings"].contains(b.key)) continue;
            const json& o = j["buildings"][b.key];
            b.name = o.value("name", b.name);
            b.workerCapacity = o.value("workerCapacity", b.workerCapacity);
            if (o.contains("category") && o["category"].is_string()) {
                BuildingCategory category;
                if (parseBuildingCategory(o["category"].get<std::string>(), category)) b.category = category;
            }
            if (o.contains("cost") && o["cost"].size() == R_COUNT) b.cost = o["cost"].get<std::array<int, R_COUNT>>();
            b.work = o.value("work", b.work); b.housing = o.value("housing", b.housing); b.claim = o.value("claim", b.claim);
            b.claimStr = o.value("claimStr", b.claimStr); b.minEra = o.value("minEra", b.minEra); b.gov = o.value("gov", b.gov);
            b.minPop = o.value("minPop", b.minPop); b.perPop = o.value("perPop", b.perPop); b.maxN = o.value("maxN", b.maxN);
            b.hp = o.value("hp", b.hp); b.food = o.value("food", b.food); b.research = o.value("research", b.research);
            b.stab = o.value("stab", b.stab); b.craft = o.value("craft", b.craft); b.trade = o.value("trade", b.trade);
            b.heal = o.value("heal", b.heal); b.defense = o.value("defense", b.defense); b.train = o.value("train", b.train);
            b.navalTraining = o.value("navalTraining", b.navalTraining);
            b.dropoff = o.value("dropoff", b.dropoff); b.harbor = o.value("harbor", b.harbor);
            b.market = o.value("market", b.market); b.score = o.value("score", b.score);
        }
    }
    if (j.contains("eras") && j["eras"].is_array()) {
        for (int i = 0; i < kEraCount && i < (int)j["eras"].size(); i++) {
            const json& o = j["eras"][i];
            auto& e = eras[i];
            e.name = o.value("name", e.name); e.points = o.value("points", e.points);
            e.materialCost = o.value("materialCost", e.materialCost); e.needRate = o.value("needRate", e.needRate);
            e.attack = o.value("attack", e.attack); e.defense = o.value("defense", e.defense);
            e.material = (uint8_t)o.value("material", (int)e.material);
        }
    }
    return true;
}

}  // namespace wb
