#include "systems/knowledge/KnowledgeConfig.hpp"

#include <fstream>
#include <functional>
#include <stdexcept>
#include <set>
#include <sstream>

#include "json.hpp"

namespace wb {
namespace knowledge {

using json = nlohmann::json;

const char* kindName(UnlockKind k) {
    switch (k) {
        case UnlockKind::Ability: return "ability";
        case UnlockKind::Building: return "building";
        case UnlockKind::Equipment: return "equipment";
        default: return "milestone";
    }
}
static UnlockKind kindFrom(const std::string& s) {
    if (s == "building") return UnlockKind::Building;
    if (s == "equipment") return UnlockKind::Equipment;
    if (s == "milestone") return UnlockKind::Milestone;
    return UnlockKind::Ability;
}

// ---------------------------------------------------------------------------------- mặc định
namespace {
Domain D(const char* k) {
    static const char* keys[kDomains] = {"wood", "stone", "metal", "farming", "maritime", "military", "trade", "scholar"};
    for (int i = 0; i < kDomains; i++) if (std::string(keys[i]) == k) return (Domain)i;
    return Domain::Wood;
}
UnlockDef U(const char* id, const char* name, const char* desc, UnlockKind kind, const char* target,
            std::vector<Requirement> req, std::vector<std::string> after = {}, int minPop = 0, float minIntel = 0.f,
            std::map<std::string, float> mods = {}) {
    UnlockDef u;
    u.id = id; u.name = name; u.desc = desc; u.kind = kind; u.target = target;
    u.requires = std::move(req); u.requiresUnlocks = std::move(after); u.minPop = minPop; u.minIntel = minIntel; u.modifiers = std::move(mods);
    return u;
}
Requirement R(const char* d, int lv) { return {D(d), lv}; }
}  // namespace

KnowledgeConfig KnowledgeConfig::defaults() {
    KnowledgeConfig c;
    auto dom = [&](const char* key, const char* name, uint8_t r, uint8_t g, uint8_t b, std::array<float, kMaxLevel> xp,
                   std::array<float, kRaces> aff, std::vector<std::string> practice) {
        DomainDef d; d.key = key; d.name = name; d.r = r; d.g = g; d.b = b; d.xpToNext = xp; d.raceAffinity = aff; d.practiceBuildings = std::move(practice);
        c.domains.push_back(d);
    };
    //            key        tên                 màu               kinh nghiệm cho bậc 1..5               Người Elf  Orc  Lùn   công trình thực hành
    dom("wood",     "Gỗ & Mộc",        150, 105,  55, { 30,  90, 220,  480, 900}, {1.0f, 1.4f, 1.0f, 0.9f}, {});
    dom("stone",    "Đá & Khai khoáng", 150, 150, 160, { 30,  90, 220,  480, 900}, {1.0f, 0.8f, 1.0f, 1.4f}, {});
    dom("metal",    "Luyện kim",       220, 120,  60, { 40, 120, 300,  650,1200}, {1.0f, 0.8f, 1.1f, 1.4f}, {"workshop", "foundry"});
    dom("farming",  "Nông nghiệp",     120, 190,  80, { 30,  90, 220,  480, 900}, {1.1f, 1.1f, 0.8f, 1.0f}, {"farm"});
    dom("maritime", "Hàng hải",         70, 150, 220, { 40, 120, 300,  650,1200}, {1.0f, 1.0f, 0.9f, 0.8f}, {"harbor", "shipyard", "naval_academy"});
    dom("military", "Quân sự",         210,  70,  70, { 40, 120, 300,  650,1200}, {1.0f, 0.9f, 1.4f, 1.1f}, {"garrison", "barracks", "archery_range", "stable", "naval_academy"});
    dom("trade",    "Thương mại",      230, 195,  70, { 40, 120, 300,  650,1200}, {1.1f, 1.0f, 0.8f, 1.1f}, {"market"});
    dom("scholar",  "Học thuật",       170, 120, 230, { 50, 150, 380,  800,1500}, {1.1f, 1.1f, 0.7f, 1.0f}, {"school", "research"});

    using K = UnlockKind;
    auto& u = c.unlocks;
    // ---- bậc đầu: dân tự "nhìn thấy" và biết làm
    u.push_back(U("chop_wood",   "Chặt cây lấy gỗ",     "Nhận biết gỗ và dựng lều thô sơ",              K::Ability,  "chop_wood",   {R("wood", 0)}));
    u.push_back(U("mine_stone",  "Khai thác đá & đất",   "Đào đá, dựng tường rào",                       K::Ability,  "mine_stone",  {R("stone", 0)}));
    u.push_back(U("forage",      "Săn bắt hái lượm",     "Ổn định lương thực ban đầu",                   K::Ability,  "forage",      {R("farming", 0)}));
    u.push_back(U("house",       "Kiến trúc nhà gỗ",     "Tăng giới hạn dân cư và sinh sản",             K::Building, "house",       {R("wood", 1)}, {"chop_wood"}));
    u.push_back(U("storage",     "Kho chứa",             "Nhà kho nhận tài nguyên",                      K::Building, "storage",     {R("wood", 2)}, {"house"}));
    u.push_back(U("workshop",    "Xưởng thủ công",       "Chế tạo công cụ và vũ khí thô",                K::Building, "workshop",    {R("metal", 1), R("wood", 2)}, {"mine_stone"}));
    u.push_back(U("farm",        "Nông nghiệp & Ruộng",  "Định cư lâu dài, tạo kho thóc",                K::Building, "farm",        {R("farming", 1)}, {"forage"}));
    u.push_back(U("terrace",     "Ruộng bậc thang",      "Tăng sản lượng lương thực",                    K::Building, "terrace",     {R("farming", 3), R("stone", 2)}, {"farm"}, 0, 0.f, {{"food_yield", 0.2f}}));
    u.push_back(U("temple",      "Đền thờ",              "Ổn định và hồi máu quanh đền",                 K::Building, "temple",      {R("scholar", 1)}, {}, 20));
    u.push_back(U("ritualtent",  "Lều nghi lễ",          "Nghi lễ cộng đồng",                            K::Building, "ritualtent",  {R("scholar", 1)}));
    // ---- định cư
    u.push_back(U("market",      "Chợ",                  "Mở giao thương trong nước",                    K::Building, "market",      {R("trade", 1), R("wood", 2)}, {"storage"}));
    u.push_back(U("plaza",       "Quảng trường",         "Tăng ổn định và hấp dẫn dân cư",               K::Building, "plaza",       {R("trade", 2), R("stone", 2)}, {"market"}));
    u.push_back(U("garrison",    "Doanh trại nhỏ",       "Huấn luyện lính bộ cơ bản",                    K::Building, "garrison",    {R("military", 0)}, {}, 15));
    u.push_back(U("watchtower",  "Tháp canh",            "Phòng thủ tầm xa",                             K::Building, "watchtower",  {R("military", 1), R("stone", 2)}, {"mine_stone"}));
    u.push_back(U("school",      "Học viện & Chữ viết",  "Tăng tốc nghiên cứu và nâng trần tri thức",    K::Building, "school",      {R("scholar", 2)}, {"house"}, 25, 0.3f));
    u.push_back(U("research",    "Viện nghiên cứu",      "Nghiên cứu chuyên sâu",                        K::Building, "research",    {R("scholar", 2), R("stone", 1)}, {}, 15, 0.4f));
    u.push_back(U("harbor",      "Bến cảng",             "Hỗ trợ thuyền ven biển",                       K::Building, "harbor",      {R("maritime", 0), R("wood", 2)}, {"storage"}));
    u.push_back(U("iron_tools",  "Luyện kim cơ bản",     "Rèn công cụ sắt và vũ khí thô",                K::Ability,  "smith_iron",  {R("metal", 2)}, {"workshop"}));
    // ---- văn minh
    u.push_back(U("ship_trade",  "Đóng thuyền buôn",     "Thương thuyền vượt biển, tận dụng hải lưu",    K::Ability,  "ship_trade",  {R("maritime", 3), R("wood", 4)}, {"harbor"}, 30, 0.4f, {{"ship_speed", 0.25f}}));
    u.push_back(U("barracks",    "Trại lính",            "Huấn luyện quân quy mô lớn",                   K::Building, "barracks",    {R("military", 2), R("metal", 1)}, {"garrison"}, 30));
    u.push_back(U("castle",      "Lâu đài & Thành luỹ",  "Thành trì kiên cố, mở doanh trại",             K::Building, "castle",      {R("military", 3), R("stone", 3), R("wood", 3)}, {"barracks"}, 40));
    u.push_back(U("archery_range", "Trường bắn cung",    "Huấn luyện cung thủ",                            K::Building, "archery_range", {R("military", 1)}, {"garrison"}, 22));
    u.push_back(U("stable",       "Chuồng ngựa",         "Huấn luyện kỵ binh",                             K::Building, "stable",     {R("military", 2), R("wood", 2)}, {"barracks"}, 28));
    u.push_back(U("naval_academy", "Học viện hải quân",  "Nghiên cứu và huấn luyện thủy thủ",             K::Building, "naval_academy", {R("maritime", 2), R("military", 1)}, {"harbor"}, 30));
    u.push_back(U("shipyard",      "Xưởng đóng tàu",     "Đóng thuyền buôn và chiến thuyền",              K::Building, "shipyard",   {R("maritime", 2), R("wood", 3)}, {"harbor"}, 25));
    u.push_back(U("foundry",     "Lò rèn đại công xưởng","Chế tạo giáp sắt, vũ khí tối tân",             K::Building, "foundry",     {R("metal", 3), R("stone", 2)}, {"iron_tools"}, 40));
    u.push_back(U("equip_iron",  "Trang bị sắt",         "Giáp và vũ khí sắt cho quân đội",              K::Equipment, "equip_iron", {R("metal", 3)}, {"iron_tools"}));
    u.push_back(U("grandmarket", "Thương nghiệp & Chợ lớn", "Tuyến giao thương, tích luỹ vàng",          K::Building, "grandmarket", {R("trade", 4)}, {"market"}, 40, 0.0f, {{"trade_yield", 0.2f}}));
    u.push_back(U("academy",     "Viện hàn lâm",         "Nghiên cứu tối thượng",                        K::Building, "academy",     {R("scholar", 4)}, {"research"}, 40, 0.5f));
    u.push_back(U("parliament",  "Tòa Quốc hội",         "Chính thể cộng hoà",                           K::Building, "parliament",  {R("scholar", 4), R("trade", 3)}, {"school"}, 60, 0.5f));
    u.push_back(U("monolith",    "Đài tưởng niệm",       "Biểu tượng văn minh",                          K::Building, "monolith",    {R("scholar", 2), R("stone", 2)}, {"temple"}, 40));
    // ---- đỉnh cao
    u.push_back(U("deep_sea",    "Viễn dương",           "Thuyền ra khơi xa, đi xuôi hải lưu nhanh hơn", K::Ability,  "deep_sea",    {R("maritime", 4), R("trade", 3)}, {"ship_trade"}, 0, 0.0f, {{"current_gain", 0.25f}}));
    u.push_back(U("equip_gold",  "Trang bị vàng",        "Vũ khí vàng, giáp cao cấp",                    K::Equipment, "equip_gold", {R("metal", 4)}, {"equip_iron"}));
    u.push_back(U("astronomy",   "Khoa học & Thiên văn", "Định vị sao, nâng cấp tối đa viện nghiên cứu", K::Milestone, "astronomy",  {R("scholar", 5), R("maritime", 3)}, {"academy"}, 60, 0.6f, {{"research_speed", 0.25f}}));
    u.push_back(U("equip_titan", "Giáp Titanium",        "Trang bị tối thượng cho quân đội",             K::Equipment, "equip_titan",{R("metal", 5), R("scholar", 4)}, {"equip_gold"}, 80, 0.6f));
    u.push_back(U("ocean_master","Làm chủ đại dương",    "Thuyền cưỡi hải lưu: xuôi dòng cực nhanh",     K::Milestone, "ocean_master",{R("maritime", 5), R("wood", 4)}, {"deep_sea"}, 0, 0.0f, {{"current_gain", 0.5f}}));
    u.push_back(U("crop_rotation", "Luân canh mùa vụ", "Luân canh và chọn giống giúp ruộng bền vững hơn", K::Milestone,
                  "crop_rotation", {R("farming", 3), R("scholar", 1)}, {"terrace"}, 25, 0.0f, {{"food_yield", 0.15f}}));
    u.push_back(U("selective_logging", "Lâm nghiệp chọn lọc", "Dụng cụ và quản lý rừng tăng hiệu quả khai thác gỗ", K::Milestone,
                  "selective_logging", {R("wood", 3), R("trade", 1)}, {"workshop"}, 20, 0.0f, {{"wood_gather_speed", 0.2f}}));
    u.push_back(U("deep_mining", "Khai mỏ chiều sâu", "Kỹ thuật chống lò giúp khai thác quặng hiệu quả hơn", K::Milestone,
                  "deep_mining", {R("stone", 3), R("metal", 2)}, {"iron_tools"}, 30, 0.25f, {{"mining_speed", 0.2f}}));
    u.push_back(U("public_health", "Vệ sinh cộng đồng", "Giảm tử vong tuổi già và cải thiện sức khỏe dân cư", K::Milestone,
                  "public_health", {R("farming", 2), R("scholar", 2)}, {"school"}, 35, 0.3f,
                  {{"birth_rate", 0.12f}, {"old_age_resistance", 0.12f}}));
    u.push_back(U("military_logistics", "Hậu cần quân đội", "Kho vận và kỷ luật giúp duy trì quân đội hiệu quả", K::Milestone,
                  "military_logistics", {R("military", 3), R("trade", 2)}, {"barracks"}, 40, 0.35f,
                  {{"recruit_speed", 0.2f}, {"soldier_upkeep", 0.15f}}));
    u.push_back(U("fortress_planning", "Quy hoạch phòng thủ", "Tổ chức tuyến đồn trú quanh các làng biên giới", K::Milestone,
                  "fortress_planning", {R("military", 4), R("stone", 3)}, {"castle"}, 50, 0.55f,
                  {{"defense_strength", 0.2f}, {"defense_priority", 0.3f}}));
    u.push_back(U("civic_planning", "Quy hoạch đô thị", "Quy hoạch khu dân cư và tái sử dụng công trình cũ", K::Milestone,
                  "civic_planning", {R("scholar", 3), R("trade", 2)}, {"school", "market"}, 45, 0.55f,
                  {{"build_speed", 0.15f}, {"urban_reform", 0.25f}}));

    c.rates = {
        {"wood_stock", 0.45f},  {"wood_build", 0.035f}, {"wood_pop", 0.0025f},
        {"stone_stock", 0.40f}, {"stone_build", 0.02f}, {"stone_pop", 0.0015f},
        {"metal_stock", 0.55f}, {"metal_build", 0.06f}, {"metal_craft", 0.5f},
        {"farm_food", 0.30f},   {"farm_build", 0.05f},  {"farm_pop", 0.002f},
        {"sea_harbor", 0.10f},  {"sea_caravan", 0.30f}, {"sea_training", 0.12f}, {"sea_fleet", 0.08f},
        {"mil_soldiers", 0.012f}, {"mil_war", 0.25f}, {"mil_casualty", 0.4f}, {"mil_build", 0.05f},
        {"trade_rate", 0.12f},  {"trade_market", 0.05f}, {"trade_caravan", 0.25f},
        {"scholar_research", 0.30f}, {"scholar_scholars", 0.04f}, {"scholar_pop", 0.0020f},
    };
    return c;
}

// ---------------------------------------------------------------------------------- kiểm tra hợp lệ
const UnlockDef* KnowledgeConfig::findUnlock(const std::string& id) const {
    for (const auto& u : unlocks) if (u.id == id) return &u;
    return nullptr;
}
int KnowledgeConfig::unlockIndex(const std::string& id) const {
    for (size_t i = 0; i < unlocks.size(); i++) if (unlocks[i].id == id) return (int)i;
    return -1;
}

std::vector<std::string> KnowledgeConfig::validate() const {
    std::vector<std::string> err;
    if ((int)domains.size() != kDomains) err.push_back("cần đúng " + std::to_string(kDomains) + " lĩnh vực");
    for (const auto& d : domains) {
        float prev = 0;
        for (float x : d.xpToNext) { if (x <= 0 || x < prev * 0.5f) err.push_back("đường cong kinh nghiệm bất thường: " + d.key); prev = x; }
        for (float a : d.raceAffinity) if (a <= 0) err.push_back("hệ số tộc phải > 0: " + d.key);
    }
    std::set<std::string> ids;
    for (const auto& u : unlocks) {
        if (u.id.empty()) err.push_back("có mục không có id");
        if (!ids.insert(u.id).second) err.push_back("id trùng: " + u.id);
        for (const auto& r : u.requires)
            if (r.level < 0 || r.level > kMaxLevel) err.push_back(u.id + ": bậc yêu cầu ngoài 0.." + std::to_string(kMaxLevel));
    }
    for (const auto& u : unlocks)
        for (const auto& a : u.requiresUnlocks)
            if (!ids.count(a)) err.push_back(u.id + ": phụ thuộc id lạ \"" + a + "\"");
    // chu trình phụ thuộc (DFS)
    std::map<std::string, int> state;   // 0 chưa, 1 đang duyệt, 2 xong
    std::function<bool(const std::string&)> dfs = [&](const std::string& id) {
        int& st = state[id];
        if (st == 2) return false;
        if (st == 1) return true;
        st = 1;
        if (const UnlockDef* u = findUnlock(id)) for (const auto& a : u->requiresUnlocks) if (ids.count(a) && dfs(a)) return true;
        state[id] = 2;
        return false;
    };
    for (const auto& u : unlocks) if (dfs(u.id)) { err.push_back("chu trình phụ thuộc quanh: " + u.id); break; }
    return err;
}

// ---------------------------------------------------------------------------------- JSON
std::string KnowledgeConfig::toJson() const {
    json j;
    j["capBase"] = capBase; j["practiceFreeLevel"] = practiceFreeLevel; j["decayRate"] = decayRate; j["crashDecay"] = crashDecay;
    j["shareInterval"] = shareInterval; j["shareStrength"] = shareStrength;
    j["capBuildings"] = json::array({capBuildings[0], capBuildings[1], capBuildings[2]});
    j["rates"] = rates;
    j["domains"] = json::array();
    for (const auto& d : domains) {
        json o;
        o["key"] = d.key; o["name"] = d.name; o["color"] = {d.r, d.g, d.b};
        o["xpToNext"] = d.xpToNext; o["raceAffinity"] = d.raceAffinity; o["practiceBuildings"] = d.practiceBuildings;
        j["domains"].push_back(o);
    }
    j["unlocks"] = json::array();
    static const char* keys[kDomains] = {"wood", "stone", "metal", "farming", "maritime", "military", "trade", "scholar"};
    for (const auto& u : unlocks) {
        json o;
        o["id"] = u.id; o["name"] = u.name; o["desc"] = u.desc; o["kind"] = kindName(u.kind); o["target"] = u.target;
        o["requires"] = json::array();
        for (const auto& r : u.requires) o["requires"].push_back({{"domain", keys[idx(r.domain)]}, {"level", r.level}});
        o["after"] = u.requiresUnlocks; o["minPop"] = u.minPop; o["minIntel"] = u.minIntel; o["modifiers"] = u.modifiers;
        j["unlocks"].push_back(o);
    }
    return j.dump(2);
}

bool KnowledgeConfig::fromJson(const std::string& text, std::string* error) {
    try {
        json j = json::parse(text);
        KnowledgeConfig c = defaults();
        c.capBase = j.value("capBase", c.capBase);
        c.practiceFreeLevel = j.value("practiceFreeLevel", c.practiceFreeLevel);
        c.decayRate = j.value("decayRate", c.decayRate);
        c.crashDecay = j.value("crashDecay", c.crashDecay);
        c.shareInterval = j.value("shareInterval", c.shareInterval);
        c.shareStrength = j.value("shareStrength", c.shareStrength);
        if (j.contains("capBuildings")) for (int i = 0; i < 3 && i < (int)j["capBuildings"].size(); i++) c.capBuildings[i] = j["capBuildings"][i].get<std::string>();
        if (j.contains("rates")) for (auto& [k, v] : j["rates"].items()) c.rates[k] = v.get<float>();
        if (j.contains("domains")) {
            c.domains.clear();
            for (const auto& o : j["domains"]) {
                DomainDef d;
                d.key = o.at("key").get<std::string>(); d.name = o.value("name", d.key);
                if (o.contains("color") && o["color"].size() == 3) { d.r = o["color"][0]; d.g = o["color"][1]; d.b = o["color"][2]; }
                const auto xp = o.at("xpToNext").get<std::vector<float>>();
                const auto af = o.at("raceAffinity").get<std::vector<float>>();
                for (int i = 0; i < kMaxLevel && i < (int)xp.size(); i++) d.xpToNext[i] = xp[i];
                for (int i = 0; i < kRaces && i < (int)af.size(); i++) d.raceAffinity[i] = af[i];
                if (o.contains("practiceBuildings")) d.practiceBuildings = o["practiceBuildings"].get<std::vector<std::string>>();
                c.domains.push_back(d);
            }
        }
        if (j.contains("unlocks")) {
            c.unlocks.clear();
            for (const auto& o : j["unlocks"]) {
                UnlockDef u;
                u.id = o.at("id").get<std::string>(); u.name = o.value("name", u.id); u.desc = o.value("desc", std::string());
                u.kind = kindFrom(o.value("kind", std::string("ability"))); u.target = o.value("target", u.id);
                for (const auto& r : o.value("requires", json::array())) {
                    const std::string dk = r.at("domain").get<std::string>();
                    int found = -1;
                    for (int i = 0; i < (int)c.domains.size(); i++) if (c.domains[i].key == dk) found = i;
                    if (found < 0) throw std::runtime_error("lĩnh vực lạ \"" + dk + "\" trong " + u.id);
                    u.requires.push_back({(Domain)found, r.at("level").get<int>()});
                }
                u.requiresUnlocks = o.value("after", std::vector<std::string>());
                u.minPop = o.value("minPop", 0); u.minIntel = o.value("minIntel", 0.f);
                u.modifiers = o.value("modifiers", std::map<std::string, float>());
                c.unlocks.push_back(u);
            }
        }
        const auto problems = c.validate();
        if (!problems.empty()) throw std::runtime_error(problems.front());
        *this = std::move(c);
        return true;
    } catch (const std::exception& e) {
        if (error) *error = e.what();
        return false;
    }
}

bool KnowledgeConfig::saveFile(const std::string& path) const {
    std::ofstream o(path);
    if (!o) return false;
    o << toJson();
    return (bool)o;
}

bool KnowledgeConfig::loadFile(const std::string& path, std::string* error) {
    std::ifstream in(path);
    if (!in) { if (error) *error = "không mở được " + path; return false; }
    std::stringstream ss; ss << in.rdbuf();
    return fromJson(ss.str(), error);
}

}  // namespace knowledge
}  // namespace wb
