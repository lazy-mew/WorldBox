#include "systems/CivSystem.hpp"

#include <algorithm>
#include <cstdio>

#include "systems/AgentAI.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/NavalSystem.hpp"
#include "systems/WeaponSystem.hpp"

#include "systems/FrontierSystem.hpp"
#include "systems/LifeSystem.hpp"
#include "systems/SettlementSystem.hpp"

namespace wb {
namespace civsys {

constexpr int kOccupationMinSoldiers = 10;

// ------------------------------------------------------------------------------ tên
std::string genName(Rng& rng, int race) {
    static const char* pre[RACE_COUNT][10] = {
        {"Al", "Bren", "Cor", "Dor", "Eld", "Fal", "Gar", "Hal", "Mar", "Val"},
        {"Ael", "Cael", "Eli", "Fae", "Gal", "Ith", "Lor", "Nim", "Syl", "Thal"},
        {"Gor", "Grim", "Kra", "Mog", "Nag", "Ruk", "Skar", "Thok", "Urg", "Zug"},
        {"Bal", "Dur", "Gim", "Khaz", "Thor", "Brom", "Dain", "Mor", "Orin", "Bof"}};
    static const char* suf[RACE_COUNT][6] = {
        {"dia", "ria", "mar", "land", "ton", "ford"},
        {"ionel", "adriel", "orien", "anor", "eth", "ilar"},
        {"gash", "dar", "mok", "nak", "bul", "rok"},
        {"in", "bar", "drum", "dak", "grim", "hold"}};
    return std::string(pre[race][rng.range(0, 10)]) + suf[race][rng.range(0, 6)];
}

static RGB hsv(float h, float sat, float v) {
    h = std::fmod(h, 360.f) / 60.f;
    int i = (int)h;
    float f = h - i, p = v * (1 - sat), q = v * (1 - sat * f), t = v * (1 - sat * (1 - f));
    float r = v, g = t, b = p;
    switch (i % 6) {
        case 1: r = q; g = v; b = p; break;
        case 2: r = p; g = v; b = t; break;
        case 3: r = p; g = q; b = v; break;
        case 4: r = t; g = p; b = v; break;
        case 5: r = v; g = p; b = q; break;
        default: break;
    }
    return RGB{(uint8_t)(r * 255), (uint8_t)(g * 255), (uint8_t)(b * 255)};
}

int createCiv(Sim& s, int race, int tile) {
    (void)tile;
    int id = 0;
    for (size_t k = 0; k < s.civs.size(); k++)
        if (!s.civs[k].alive) { id = (int)k + 1; break; }
    if (!id) {
        if ((int)s.civs.size() >= kMaxCivs) return 0;
        s.civs.emplace_back();
        id = (int)s.civs.size();
    }
    Civ& c = s.civs[id - 1];
    c = Civ{};
    c.id = (uint8_t)id; c.alive = true; c.race = (uint8_t)race;
    std::snprintf(c.name, sizeof(c.name), "%s", genName(s.rng, race).c_str());
    c.color = hsv(std::fmod(id * 137.508f, 360.f), 0.65f + 0.3f * s.rng.f(), 0.95f);
    c.intel = clampf(s.cfg.races[race].intel + s.rng.rf(-0.15f, 0.15f), 0.05f, 1.0f);
    c.foundedYear = c.govSince = c.lastElection = s.year();
    c.stability = s.cfg.govs[GOV_TRIBAL].stability;
    c.stock[R_WOOD] = 40; c.food = 60;
    c.discovered = (uint8_t)((1 << R_WOOD));
    s.knowledge.resetCiv(id, race);
    s.extra[id] = CivExtra{};
    if ((int)s.cache.size() < id) s.cache.resize(id);
    for (int o = 0; o < 256; o++) {
        s.war[id][o] = s.war[o][id] = 0;
        s.warSince[id][o] = s.warSince[o][id] = 0;
        s.metTrade[id][o] = s.metTrade[o][id] = 0;
        s.friction[id][o] = s.friction[o][id] = 0;
        const Civ* oc = s.civ(o);
        int v = (oc && oc->alive) ? (int)((s.cfg.races[race].affinity[oc->race] + s.cfg.races[oc->race].affinity[race]) * 0.75f) : 0;
        s.rel[id][o] = s.rel[o][id] = (int8_t)v;
    }
    return id;
}

int foundAt(Sim& s, int race, int tile, const std::vector<int>& members) {
    if (race < 0 || race >= RACE_COUNT || tile < 0 || tile >= s.map.count()) return 0;
    Civ prospectiveCiv;
    prospectiveCiv.race = static_cast<uint8_t>(race);
    if (!buildsys::canBuildAt(s, prospectiveCiv, BLD_TOWNHALL, tile)) return 0;

    int id = createCiv(s, race, tile);
    if (!id) return 0;
    if (buildsys::place(s, id, BLD_TOWNHALL, tile, true) < 0) {
        s.civs[id - 1].alive = false;
        return 0;
    }
    for (int m : members) s.ag.civ[m] = (uint8_t)id;
    s.civs[id - 1].capital = tile;
    s.log(3, "%s được thành lập", s.civName(id).c_str());
    return id;
}

void collapse(Sim& s, Civ& c, const char* why) {
    int victorId = 0;
    if (c.atWar && c.warEnemy != c.id && s.civ(c.warEnemy) && s.civ(c.warEnemy)->alive &&
        s.war[c.id][c.warEnemy]) {
        victorId = c.warEnemy;
    } else if (c.atWar) {
        for (const Civ& other : s.civs)
            if (other.alive && other.id != c.id && s.war[c.id][other.id]) { victorId = other.id; break; }
    }

    Civ* victor = s.civ(victorId);
    const bool annexed = victor && victor->alive;
    if (annexed) {
        s.log(3, "%s bị tiêu diệt và sáp nhập vào %s", s.civName(c.id).c_str(), s.civName(victorId).c_str());
        s.knowledge.transfer(c.id, victorId, 0.25f);
        for (int r = 1; r < R_COUNT; ++r) {
            victor->stock[r] += c.stock[r];
            c.stock[r] = 0;
        }
        victor->food += c.food;
        c.food = 0;
    } else {
        s.log(3, "%s %s", s.civName(c.id).c_str(), why);
    }
    c.alive = false;
    for (int i = 0; i < (int)s.ag.size(); i++) if (s.ag.civ[i] == c.id) s.ag.civ[i] = 0;
    for (int bi = 0; bi < (int)s.blds.size(); bi++)
        if (s.blds[bi].alive && s.blds[bi].civ == c.id) buildsys::destroy(s, bi, 0);
    s.caravans.erase(std::remove_if(s.caravans.begin(), s.caravans.end(), [&](const Caravan& caravan) {
        return caravan.from == c.id || caravan.to == c.id;
    }), s.caravans.end());
    s.marchRoutes.erase(std::remove_if(s.marchRoutes.begin(), s.marchRoutes.end(),
    [&](const MarchRoute& r) { return r.fromCiv == c.id || r.toCiv == c.id; }),
    s.marchRoutes.end());
    s.fleet.erase(std::remove_if(s.fleet.begin(), s.fleet.end(), [&](const NavalShip& ship) {
        return ship.civ == c.id;
    }), s.fleet.end());
    for (int o = 0; o < 256; o++) { s.war[c.id][o] = s.war[o][c.id] = 0; }
    buildsys::recomputeTerritory(s);
}

namespace {

float fertility(uint8_t biome) {
    switch (biome) {
        case B_PLAINS: return 1.0f;
        case B_JUNGLE: return 0.85f;
        case B_TUNDRA: return 0.5f;
        case B_DESERT: return 0.4f;
        case B_VOLCANIC: return 0.35f;
        default: return 0.3f;
    }
}

float dist2(const Sim& s, int a, int b) {
    float dx = (float)(a % s.map.w - b % s.map.w), dy = (float)(a / s.map.w - b / s.map.w);
    return dx * dx + dy * dy;
}

void updateWarTargets(Sim& s) {
    for (Civ& c : s.civs) {
        if (!c.alive || !c.atWar || c.capital < 0) { if (c.alive) c.warTarget = -1; continue; }
        int best = -1;
        float bd = 1e18f;
        for (const Building& b : s.blds) {
            if (!b.alive || !b.done || !s.war[c.id][b.civ]) continue;
            float d = dist2(s, b.tile, c.capital);
            if (d < bd) { bd = d; best = b.tile; }
        }
        if (best < 0) {
            for (int i = 0; i < (int)s.ag.size(); i++) {
                int cj = s.ag.civ[i];
                if (!cj || !s.war[c.id][cj]) continue;
                int t = s.tileOf(s.ag.x[i], s.ag.y[i]);
                float d = dist2(s, t, c.capital);
                if (d < bd) { bd = d; best = t; }
            }
        }
        c.warTarget = best;
    }
}

}  // namespace

void declareWar(Sim& s, int a, int b) {
    s.war[a][b] = s.war[b][a] = 1;
    s.warSince[a][b] = s.warSince[b][a] = (int16_t)s.year();
    s.rel[a][b] = s.rel[b][a] = -85;
    life::onWarDeclared(s, a, b);
    s.log(1, "%s tuyên chiến với %s", s.civName(a).c_str(), s.civName(b).c_str());

    // --- TẠO ĐƯỜNG HÀNH QUÂN ---
    const Civ* A = s.civ(a);
    const Civ* B = s.civ(b);
    if (A && B && A->alive && B->alive && A->capital >= 0 && B->capital >= 0) {
        MarchRoute mr;
        mr.fromCiv = (uint8_t)a; mr.toCiv = (uint8_t)b;
        mr.fromTile = A->capital;            // hoặc điểm tập trung quân
        mr.toTile = B->capital;
        s.paths.budget = 40000;
        s.paths.astar(s.map, mr.fromTile, mr.toTile, PM_LAND, 1.2f, 30000, mr.path);
        if (!mr.path.empty()) {
            std::reverse(mr.path.begin(), mr.path.end()); // A* trả về từ đích về start
            s.marchRoutes.push_back(std::move(mr));
        }
    }
}

void gatherIntel(Sim& s, int observer, int target) {
    if (observer <= 0 || target <= 0 || observer == target) return;
    Civ* O = s.civ(observer);
    Civ* T = s.civ(target);
    if (!O || !O->alive || !T || !T->alive) return;

    CivIntel& in = s.intel[observer][target];
    in.level = std::min<uint8_t>(4, in.level + 1);
    in.lastSeenYear = s.year();

    auto noise = [&](float v, float pct) { return v * (1.f + s.rng.rf(-pct, pct)); };

    // Mỗi lần chỉ lộ thêm một phần thông tin; các trường đã biết vẫn giữ snapshot cũ
    // cho đến khi có lần gather sau cập nhật lại (đúng ý "chỉ biết lúc rời đi").
    if (in.level >= 1) {
        in.pop = (int32_t)std::max(0.f, noise((float)T->pop, 0.10f));
        if (in.capital < 0) in.capital = T->capital;
    }
    if (in.level >= 2) {
        in.armyPower = noise(weapons::armyPower(s, target) + naval::fleetPower(s, target), 0.15f);
        in.food = noise(T->food, 0.15f);
    }
    if (in.level >= 3) {
        in.gov = T->gov; in.era = T->era;
        for (int r = 0; r < R_COUNT; r++) in.stock[r] = noise(T->stock[r], 0.15f);
    }
    if (in.level >= 4) {
        in.atWar = T->atWar ? 1 : 0;
        in.warEnemy = T->warEnemy;
        in.stability = T->stability;
        in.capital = T->capital;   // làm mới vị trí thủ đô
    }
}


void makePeace(Sim& s, int a, int b) {
    s.war[a][b] = s.war[b][a] = 0;
    s.rel[a][b] = s.rel[b][a] = -25;
    s.log(1, "%s và %s ký hòa ước", s.civName(a).c_str(), s.civName(b).c_str());
    s.marchRoutes.erase(std::remove_if(s.marchRoutes.begin(), s.marchRoutes.end(),
        [&](const MarchRoute& r) {
            return (r.fromCiv == a && r.toCiv == b) || (r.fromCiv == b && r.toCiv == a);
        }), s.marchRoutes.end());
}

namespace {

// ----------------------------------------------------------------------------- mỗi giây
void econ(Sim& s) {
    const Config& cfg = s.cfg;
    const int n = (int)s.civs.size();
    for (Civ& c : s.civs) { c.pop = c.adults = c.soldiers = c.scholars = 0; }
    for (Building& b : s.blds) { b.slots = 0; b.workers = 0; }
    std::vector<int> anchor(n + 1, -1);
    Agents& A = s.ag;
    for (int i = 0; i < (int)A.size(); i++) {
        if (A.flags[i] & F_DEAD) continue;
        Civ* c = s.civ(A.civ[i]);
        if (!c || !c->alive) continue;
        c->pop++;
        if (A.age[i] >= kAdultAge) c->adults++;
        if (A.role[i] == ROLE_SOLDIER) c->soldiers++;
        if (A.role[i] == ROLE_SCHOLAR) {
            c->scholars++;
            int bi = A.target[i];
            if (A.state[i] == S_WORK && bi >= 0 && bi < (int)s.blds.size() && s.blds[bi].alive) {
                float dx = (s.blds[bi].tile % s.map.w + 0.5f) - A.x[i], dy = (s.blds[bi].tile / s.map.w + 0.5f) - A.y[i];
                if (dx * dx + dy * dy < 4.0f) s.blds[bi].slots++;
            }
        }
        if (A.state[i] == S_BUILD) {
            int bi = A.target[i];
            if (bi >= 0 && bi < (int)s.blds.size() && s.blds[bi].alive) s.blds[bi].workers++;
        }
        anchor[c->id] = s.tileOf(A.x[i], A.y[i]);
    }
    buildsys::recount(s);

    std::vector<float> foodIn(n + 1, 0.f);
    std::vector<float> slotCap(n + 1, 0.f);
    for (Building& b : s.blds) {
        if (!b.alive || !b.done) continue;
        const BuildingDef& d = cfg.blds[b.type];
        const Civ* c = s.civ(b.civ);
        if (!c) continue;
        if (b.type == BLD_FOUNDRY &&
            s.tickCount % (cfg.ticksPerSecond * 3) < cfg.ticksPerSecond) {
            for (Building& storage : s.blds) {
                if (!storage.alive || !storage.done || storage.type != BLD_STORAGE || storage.civ != b.civ) continue;
                if (storage.stock[R_IRON] >= 2) {
                    storage.stock[R_IRON] -= 2;
                    if (Civ* owner = s.civ(b.civ))
                        owner->stock[R_IRON] = std::max(0.f, owner->stock[R_IRON] - 2.f);
                    buildsys::addToStorage(s, (int)(&storage - s.blds.data()), R_METAL, 1);
                    break;
                }
            }
        }
        if (d.food > 0) {
            const float yield = std::max(0.f, 1.f + s.knowledge.modifier(c->id, "food_yield"));
            foodIn[b.civ] += d.food * fertility(s.map.tiles[b.tile].biome) * (1.0f + 0.06f * c->era) * yield;
        }
        if (d.research > 0) slotCap[b.civ] += 5;
    }

    // chiến tranh: cờ & mục tiêu
    for (Civ& c : s.civs) {
        if (!c.alive) continue;
        c.atWar = false;
        for (int o = 1; o <= n; o++) if (s.war[c.id][o] && s.civs[o - 1].alive) { c.atWar = true; c.warEnemy = (uint8_t)o; break; }
    }
    if (s.tickCount % (cfg.ticksPerSecond * 3) < cfg.ticksPerSecond) updateWarTargets(s);

    const int y = s.year();
    for (Civ& c : s.civs) {
        if (!c.alive) continue;
        if (c.capital < 0 && anchor[c.id] >= 0) c.capital = anchor[c.id];
        if (c.pop == 0) { collapse(s, c, "đã diệt vong"); continue; }
        const GovDef& gv = cfg.govs[c.gov];
        const RaceDef& rd = cfg.races[c.race];
        c.peakPop = std::max(c.peakPop, c.pop);

        // --- dân khám phá khoáng sản quanh lãnh thổ (ngoài thám hiểm xa)
        if (c.capital >= 0) {
            int cx = c.capital % s.map.w, cy = c.capital / s.map.w;
            int rad = 10 + (int)(std::sqrt((float)c.pop) * 2.0f);
            for (int k = 0; k < 24; k++) {
                int x = cx + s.rng.range(-rad, rad + 1), y = cy + s.rng.range(-rad, rad + 1);
                if (!s.map.in(x, y)) continue;
                const Tile& tl = s.map.tiles[s.map.idx(x, y)];
                if (tl.resource && (tl.ownerCivId == 0 || tl.ownerCivId == c.id)) c.discovered |= (uint8_t)(1 << tl.resource);
            }
        }

        // --- lương thực
        float cons = c.pop * 0.022f;
        c.foodRate = foodIn[c.id] - cons;
        float foodCap = 200.f + 250.f * (c.bcount[BLD_STORAGE] + c.bcount[BLD_TOWNHALL]);
        c.food = clampf(c.food + c.foodRate, 0.f, foodCap);
        c.starving = c.food <= 0.01f && c.pop > 3;

        // --- thuế & quân lương
        const float upkeep = clampf(1.0f - s.knowledge.modifier(c.id, "soldier_upkeep"), 0.55f, 1.0f);
        c.stock[R_GOLD] += c.pop * 0.0010f * gv.tax - c.soldiers * 0.0016f * upkeep;
        if (c.stock[R_GOLD] < 0) c.stock[R_GOLD] = 0;
        float storeCap = 150.f + 150.f * (c.bcount[BLD_STORAGE] + c.bcount[BLD_TOWNHALL]);
        for (int r = 1; r < R_COUNT; r++) c.stock[r] = std::min(c.stock[r], storeCap);

        // --- phân vai
        const float foodSecurity = c.starving ? 0.25f : (c.food < c.pop * 0.15f ? 0.65f : 1.0f);
        const float ratio = gv.soldierRatio * (c.atWar ? 1.45f : 1.0f) *
            (c.trainRate > 0 ? 1.0f : 0.35f) * (0.6f + 0.4f * gv.recruit) * foodSecurity;
        const int desired = std::min((int)std::floor(c.adults * 0.35f),
            (int)std::lround(c.adults * ratio) + (c.atWar ? std::min(2, c.adults / 20) : 0));
        c.needSoldiers = desired - c.soldiers;
        c.needScholars = std::min((int)slotCap[c.id] - c.scholars, (int)(c.adults * 0.14f) - c.scholars);

        // --- nghiên cứu: tiến hoá Gỗ -> Đá -> Sắt -> Vàng -> Kim cương -> Titanium
        const float researchBonus = std::max(0.f, 1.f + s.knowledge.modifier(c.id, "research_speed"));
        c.researchRate = (0.25f + c.buildResearch) * gv.research * rd.research * (0.75f + 0.5f * c.intel) * researchBonus;
        if (c.era < kEraCount - 1) {
            const EraDef& ne = cfg.eras[c.era + 1];
            bool disc = c.discovered & (1 << ne.material);
            bool built = c.buildResearch >= ne.needRate;
            if (disc && built) c.research = std::min(ne.points, c.research + c.researchRate);
            if (disc && built && c.research >= ne.points && c.stock[ne.material] >= ne.materialCost) {
                c.stock[ne.material] -= ne.materialCost;
                c.era++; c.research = 0;
                s.log(2, "%s bước vào %s", s.civName(c.id).c_str(), ne.name.c_str());
                if (c.era == kEraCount - 1) s.log(2, "%s sắp trang bị giáp Titanium phát sáng cho quân lính", s.civName(c.id).c_str());
            }
        }
        // --- chế tạo vũ khí/giáp của kỷ nguyên hiện tại (cần xưởng)
        bool equipmentAllowed = true;
        if (c.era == 2) {
            equipmentAllowed = s.knowledge.allowsAbility(c.id, "smith_iron") &&
                               s.knowledge.allowsEquipment(c.id, "equip_iron");
        } else if (c.era == 3) {
            equipmentAllowed = s.knowledge.allowsEquipment(c.id, "equip_gold");
        } else if (c.era == 5) {
            equipmentAllowed = s.knowledge.allowsEquipment(c.id, "equip_titan");
        }
        if (c.equipTier < c.era && c.craftRate > 0 && equipmentAllowed) {
            if (c.craft <= 0) {
                uint8_t mat = cfg.eras[c.era].material;
                float cost = 12.f + 6.f * c.era;
                if (c.stock[mat] >= cost) { c.stock[mat] -= cost; c.craft = 0.001f; }
            } else {
                c.craft += c.craftRate;
                if (c.craft >= 20.f + 4.f * c.era) {
                    c.equipTier = c.era; c.craft = 0;
                    if (c.era >= 2) s.log(2, "%s trang bị vũ khí %s cho quân đội", s.civName(c.id).c_str(), cfg.eras[c.era].name.c_str());
                }
            }
        }

        // --- ổn định
        float stab = 0;
        for (int t = 1; t < BLD_COUNT; t++) stab += cfg.blds[t].stab * std::min(c.bcount[t], 3);
        float target = gv.stability + std::min(stab, 28.f) + (c.food > 20 ? 4.f : -12.f) - (c.starving ? 15.f : 0.f) +
                       (c.stock[R_GEMS] >= 15 ? 4.f : 0.f) - c.weariness * 0.4f - (c.pop > c.capacity * 1.15f + 4 ? 8.f : 0.f);
        c.stability = clampf(c.stability + clampf(target - c.stability, -1.5f, 1.5f), 0.f, 100.f);
        c.weariness *= 0.985f;
        (void)y;
    }
    weapons::refreshTiers(s);
}

void updateOccupations(Sim& s, float dt) {
    // Xóa occupation không còn hợp lệ
    s.occupations.erase(std::remove_if(s.occupations.begin(), s.occupations.end(),
        [&](const Occupation& o) {
            const Civ* att = s.civ(o.attackerCiv);
            const Civ* def = s.civ(o.defenderCiv);
            return !att || !att->alive || !def || !def->alive || !s.war[o.attackerCiv][o.defenderCiv];
        }), s.occupations.end());

    const int n = (int)s.civs.size();
    for (int a = 1; a <= n; a++) {
        Civ& A = s.civs[a - 1];
        if (!A.alive) continue;
        for (int b = 1; b <= n; b++) {
            if (a == b) continue;
            Civ& B = s.civs[b - 1];
            if (!B.alive || !s.war[a][b]) continue;
            if (A.race != B.race) continue;   // khác tộc: không chiếm được, vẫn collapse như cũ

            auto towns = settlements::collect(s, b);
            for (const auto& town : towns) {
                if (town.centerTile < 0 || town.centerTile >= s.map.count()) continue;
                const float cx = town.centerTile % s.map.w + 0.5f;
                const float cy = town.centerTile / s.map.w + 0.5f;

                int count = 0;
                for (int i = 0; i < (int)s.ag.size(); i++) {
                    if (s.ag.flags[i] & F_DEAD) continue;
                    if (s.ag.role[i] != ROLE_SOLDIER) continue;
                    if (s.ag.civ[i] != a) continue;
                    const float dx = s.ag.x[i] - cx, dy = s.ag.y[i] - cy;
                    if (dx * dx + dy * dy > 14.f * 14.f) continue;
                    const int tile = s.tileOf(s.ag.x[i], s.ag.y[i]);
                    if (s.map.tiles[tile].ownerCivId != b) continue;   // phải đứng trên lãnh thổ B
                    count++;
                }
                if (count < kOccupationMinSoldiers) continue;   // cần ít nhất 3 lính

                Occupation* occ = nullptr;
                for (Occupation& o : s.occupations)
                    if (o.centerTile == town.centerTile && o.attackerCiv == a && o.defenderCiv == b) { occ = &o; break; }
                if (!occ) {
                    Occupation o;
                    o.centerTile = town.centerTile;
                    o.attackerCiv = (uint8_t)a;
                    o.defenderCiv = (uint8_t)b;
                    s.occupations.push_back(o);
                    occ = &s.occupations.back();
                }

                occ->progress = std::min(1.0f, occ->progress + dt * 0.02f * (count / kOccupationMinSoldiers));
                if (occ->progress >= 1.0f) {
                    // Chuyển công trình trong khu định cư sang bên tấn công
                    for (int bi : town.buildings) {
                        if (bi < 0 || bi >= (int)s.blds.size()) continue;
                        Building& bld = s.blds[bi];
                        if (!bld.alive) continue;
                        bld.civ = (uint8_t)a;
                        if (bld.type == BLD_TOWNHALL && B.capital == bld.tile) B.capital = -1;
                    }
                    // Chuyển dân trong bán kính sang bên tấn công
                    for (int i = 0; i < (int)s.ag.size(); i++) {
                        if (s.ag.civ[i] != b) continue;
                        const float dx = s.ag.x[i] - cx, dy = s.ag.y[i] - cy;
                        if (dx * dx + dy * dy <= 14.f * 14.f) s.ag.civ[i] = (uint8_t)a;
                    }
                    buildsys::recomputeTerritory(s);
                    settlements::recomputeTerritories(s);
                    s.log(3, "%s chiếm đóng một khu định cư của %s", s.civName(a).c_str(), s.civName(b).c_str());
                    occ->progress = -1.f;   // đánh dấu xóa
                }
            }
        }
    }
    s.occupations.erase(std::remove_if(s.occupations.begin(), s.occupations.end(),
        [](const Occupation& o) { return o.progress < 0.f; }), s.occupations.end());
}

// ----------------------------------------------------------------------------- lập quốc
void foundCivs(Sim& s) {
    Agents& A = s.ag;
    int tried = 0;
    const int n = (int)A.size();
    if (n == 0) return;
    for (int k = 0; k < n && tried < 40; k++) {
        int i = (k * 7 + s.tickCount) % n;
        if (A.civ[i] != 0 || (A.flags[i] & F_DEAD) || A.age[i] < kAdultAge) continue;
        tried++;
        std::vector<int> mates;
        s.sh.query(A.x[i], A.y[i], 7.f, [&](int j) {
            if (j != i && A.civ[j] == 0 && A.race[j] == A.race[i] && !(A.flags[j] & F_DEAD) && A.age[j] >= kAdultAge) mates.push_back(j);
        });
        if ((int)mates.size() < 2) continue;
        mates.push_back(i);
        // tìm ô đặt Trung tâm
        int site = -1;
        for (int t = 0; t < 14 && site < 0; t++) {
            int x = (int)A.x[i] + s.rng.range(-4, 5), y = (int)A.y[i] + s.rng.range(-4, 5);
            if (!s.map.in(x, y)) continue;
            int ti = s.map.idx(x, y);
            const Tile& tl = s.map.tiles[ti];
            if (tl.height < 0 || tl.height > 70 || tl.ownerCivId != 0 || tl.resource != R_NONE || s.map.bldAt[ti] >= 0) continue;
            if (tl.biome == B_VOLCANIC && !s.cfg.races[A.race[i]].heatResist) continue;
            bool clear = true;
            for (int q = 0; q < 6; q++) {
                int qx = x + s.rng.range(-8, 9), qy = y + s.rng.range(-8, 9);
                if (s.map.in(qx, qy) && s.map.tiles[s.map.idx(qx, qy)].ownerCivId != 0) { clear = false; break; }
            }
            if (clear) site = ti;
        }
        if (site < 0) continue;
        if (mates.size() > 10) mates.resize(10);
        foundAt(s, A.race[i], site, mates);
        s.map.ownerDirty = true;
        return;   // tối đa 1 vương quốc mỗi lượt
    }
}

// ----------------------------------------------------------------------------- ly khai
}  // namespace

// Lõi ly khai: một ngôi làng/thành phố quanh `centerTile` (bán kính R) tách khỏi vương quốc `civId`
// thành vương quốc mới. Dùng chung cho ly khai tự nhiên (splitCiv) và quyền năng "Kích động ly khai" của Chúa.
int secede(Sim& s, int civId, int centerTile, float radius, bool takeCapital) {
    Civ* oc0 = s.civ(civId);
    if (!oc0 || !oc0->alive || !s.map.in(centerTile % s.map.w, centerTile / s.map.w)) return 0;
    const float R2 = radius * radius;
    std::vector<int> mem;
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if (s.ag.civ[i] != civId) continue;
        float dx = s.ag.x[i] - (centerTile % s.map.w), dy = s.ag.y[i] - (centerTile / s.map.w);
        if (dx * dx + dy * dy < R2) mem.push_back(i);
    }
    if (mem.empty()) return 0;
    const int oldRace = oc0->race;
    int id = createCiv(s, oldRace, centerTile);
    if (!id) return 0;
    Civ& nc = s.civs[id - 1];
    Civ& oc = s.civs[civId - 1];   // tham chiếu có thể bị vô hiệu bởi emplace_back
    nc.capital = centerTile;
    nc.era = oc.era; nc.equipTier = oc.equipTier; nc.discovered = oc.discovered;
    const float share = std::clamp((float)mem.size() / std::max(1, oc.pop), 0.15f, 0.6f);
    for (int r = 1; r < R_COUNT; r++) { nc.stock[r] = oc.stock[r] * share; oc.stock[r] *= 1.f - share; }
    nc.food = oc.food * share; oc.food *= 1.f - share;
    s.knowledge.inherit(id, civId, share);
    for (int m : mem) s.ag.civ[m] = (uint8_t)id;
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        Building& b = s.blds[bi];
        if (!b.alive || b.civ != oc.id) continue;
        if (b.type == BLD_TOWNHALL && !(takeCapital && b.tile == oc.capital)) continue;
        if (dist2(s, b.tile, centerTile) >= R2) continue;
        b.civ = (uint8_t)id;
        if (b.type == BLD_TOWNHALL) { nc.capital = b.tile; oc.capital = -1; }   // cả thủ đô ly khai: vương quốc cũ chọn lại thủ đô
    }
    const int capitalBuilding = nc.capital >= 0 && nc.capital < s.map.count() ? s.map.bldAt[nc.capital] : -1;
    const bool hasCapitalBuilding = capitalBuilding >= 0 && capitalBuilding < (int)s.blds.size() &&
        s.blds[capitalBuilding].alive && s.blds[capitalBuilding].done &&
        s.blds[capitalBuilding].civ == id && s.blds[capitalBuilding].tile == nc.capital;
    if (!hasCapitalBuilding) {
        nc.capital = -1;
        int site = -1;
        const int cx = centerTile % s.map.w, cy = centerTile / s.map.w;
        auto validTownhallSite = [&](int tile) {
            return buildsys::canBuildAt(s, nc, BLD_TOWNHALL, tile);
        };
        if (validTownhallSite(centerTile)) site = centerTile;
        else {
            float siteDistance = 1e30f;
            const int searchRadius = (int)std::ceil(radius);
            for (int y = std::max(0, cy - searchRadius); y <= std::min(s.map.h - 1, cy + searchRadius); ++y)
                for (int x = std::max(0, cx - searchRadius); x <= std::min(s.map.w - 1, cx + searchRadius); ++x) {
                    const int tile = s.map.idx(x, y);
                    const float dx = (float)(x - cx), dy = (float)(y - cy);
                    const float distance = dx * dx + dy * dy;
                    if (distance > R2 || distance >= siteDistance || !validTownhallSite(tile)) continue;
                    site = tile;
                    siteDistance = distance;
                }
        }
        if (site >= 0 && buildsys::place(s, id, BLD_TOWNHALL, site, true) >= 0) {
            nc.capital = site;
        } else {
            int nearest = -1;
            float nearestDistance = 1e30f;
            for (const Building& b : s.blds) {
                if (!b.alive || !b.done || b.civ != id) continue;
                const BuildingDef& def = s.cfg.blds[b.type];
                if (b.type != BLD_HOUSE && !def.dropoff) continue;
                const float dx = (float)(b.tile % s.map.w - cx);
                const float dy = (float)(b.tile / s.map.w - cy);
                const float distance = dx * dx + dy * dy;
                if (distance < nearestDistance) { nearest = b.tile; nearestDistance = distance; }
            }
            if (nearest >= 0) nc.capital = nearest;
        }
    }
    for (int o = 1; o <= (int)s.civs.size(); o++) if (o != id && o != oc.id) { s.rel[id][o] = s.rel[o][id] = s.rel[oc.id][o]; }
    s.war[id][oc.id] = s.war[oc.id][id] = 1;
    s.warSince[id][oc.id] = s.warSince[oc.id][id] = (int16_t)s.year();
    s.rel[id][oc.id] = s.rel[oc.id][id] = -80;
    nc.stability = 50; oc.stability = std::min(100.f, oc.stability + 15.f);
    s.log(3, "%s bị ly khai: %s tách ra thành lập vương quốc mới", s.civName(oc.id).c_str(), s.civName(id).c_str());
    s.map.ownerDirty = true;
    buildsys::recomputeTerritory(s);
    return id;
}

namespace {

void splitCiv(Sim& s, Civ& c) {
    if (c.capital < 0) return;
    const CivCache& cc = s.cache[c.id - 1];
    int far = -1;
    float bd = 14.f * 14.f;
    for (int bi : cc.houses) {
        float d = dist2(s, s.blds[bi].tile, c.capital);
        if (d > bd) { bd = d; far = bi; }
    }
    if (far < 0) return;
    int ht = s.blds[far].tile;
    int count = 0;
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if (s.ag.civ[i] != c.id) continue;
        float dx = s.ag.x[i] - (ht % s.map.w), dy = s.ag.y[i] - (ht / s.map.w);
        if (dx * dx + dy * dy < 16.f * 16.f) count++;
    }
    if (count < 4) return;
    secede(s, c.id, ht, 16.f, false);
}


// ----------------------------------------------------------------------------- chính trị
void evalGov(Sim& s, Civ& c) {
    const Config& cfg = s.cfg;
    const int y = s.year();
    if (y - c.govSince < 30) return;
    const bool human = c.race == RACE_HUMAN;
    float sc[GOV_COUNT];
    sc[GOV_TRIBAL] = std::max(0.2f, 1.0f - 0.012f * std::max(0, c.pop - 40));
    sc[GOV_FEUDAL] = (c.era >= 1 && c.pop >= 30) ? 0.9f + (c.race == RACE_ORC ? 0.5f : 0.f) + (c.atWar ? 0.4f : 0.f) : -9.f;
    sc[GOV_MONARCHY] = (c.era >= 2 && c.pop >= 60) ? 0.85f + (human ? 0.3f : 0.f) + (c.race == RACE_DWARF ? 0.2f : 0.f) + (c.tradeRate > 1.5f ? 0.2f : 0.f) : -9.f;
    sc[GOV_REPUBLIC] = (c.era >= 3 && c.pop >= 100) ? 0.8f + (human ? 0.4f : 0.f) + (c.race == RACE_ELF ? 0.35f : 0.f) - (c.race == RACE_ORC ? 0.5f : 0.f) : -9.f;
    sc[c.gov] += human ? 0.45f : 0.8f;                          // Người dễ chuyển đổi chế độ nhất
    for (int g = 0; g < GOV_COUNT; g++) sc[g] += s.rng.rf(0, human ? 0.8f : 0.35f);
    int best = c.gov;
    for (int g = 0; g < GOV_COUNT; g++) if (sc[g] > sc[best]) best = g;
    if (best == c.gov) return;
    std::string nm = s.civName(c.id);
    s.log(3, "%s chuyển từ %s sang %s", nm.c_str(), cfg.govs[c.gov].name.c_str(), cfg.govs[best].name.c_str());
    c.gov = (uint8_t)best; c.govSince = y;
    c.stability = std::max(10.f, c.stability - 12.f);
    s.map.ownerDirty = true;
}

void diplomacy(Sim& s) {
    const Config& cfg = s.cfg;
    const int n = (int)s.civs.size(), y = s.year();
    for (int a = 1; a <= n; a++) {
        Civ& A = s.civs[a - 1];
        if (!A.alive) continue;
        for (int b = a + 1; b <= n; b++) {
            Civ& B = s.civs[b - 1];
            if (!B.alive) continue;
            float base = (cfg.races[A.race].affinity[B.race] + cfg.races[B.race].affinity[A.race]) * 1.6f + s.pactBias[a][b];   // pactBias: do Chúa kích động
            float r = s.rel[a][b];
            r += (base - r) * 0.06f;
            r -= std::min(10.f, s.friction[a][b] * 0.08f);
            if (A.gov == GOV_FEUDAL || B.gov == GOV_FEUDAL) r -= 0.8f;
            if (A.gov >= GOV_MONARCHY && B.gov >= GOV_MONARCHY) r += 1.5f;
            if (s.war[a][b]) r -= 2.f;
            else if (A.tradeRate > 0 && B.tradeRate > 0 && r > 0) r += 2.f;      // thương mại làm gắn kết
            r += s.rng.rf(-3.f, 3.f);
            s.rel[a][b] = s.rel[b][a] = (int8_t)clampf(r, -100.f, 100.f);

            if (s.war[a][b]) {
                int years = y - s.warSince[a][b];
                float p = clampf(0.08f + 0.06f * (years - 3) + 0.01f * (A.weariness + B.weariness), 0.f, 0.9f);
                const float pa = weapons::armyPower(s, a), pb = weapons::armyPower(s, b);
                const bool crushed = std::min(pa, pb) < 0.3f * std::max(pa, pb);
                if (years >= 3 && s.rng.chance(crushed ? p + 0.35f : p)) {
                    if (crushed) {
                        Civ& L = pa < pb ? A : B; Civ& W = pa < pb ? B : A;
                        const float food = L.food * 0.3f, gold = L.stock[R_GOLD] * 0.4f;
                        L.food -= food; W.food += food; L.stock[R_GOLD] -= gold; W.stock[R_GOLD] += gold;
                        L.stability = std::max(0.f, L.stability - 10.f);
                        s.log(1, "%s đầu hàng và cống nạp cho %s", s.civName(L.id).c_str(), s.civName(W.id).c_str());
                    }
                    makePeace(s, a, b);
                }
            }
        }
    }
    // tuyên chiến
    for (int a = 1; a <= n; a++) {
        Civ& A = s.civs[a - 1];
        if (!A.alive || A.soldiers < 4 || A.capital < 0) continue;
        int wars = 0;
        for (int o = 1; o <= n; o++) wars += s.war[a][o];
        if (wars >= 2) continue;
        float aggr = (A.race == RACE_ORC ? 1.7f : A.race == RACE_ELF ? 0.8f : 1.0f);
        aggr *= (A.gov == GOV_FEUDAL ? 1.6f : A.gov == GOV_TRIBAL ? 0.8f : A.gov == GOV_MONARCHY ? 0.35f : 0.5f);
        for (int b = 1; b <= n; b++) {
            if (b == a || !s.civs[b - 1].alive || s.war[a][b] || s.rel[a][b] > -45) continue;
            Civ& B = s.civs[b - 1];
            if (B.capital < 0) continue;
            bool near = s.friction[a][b] > 3 || dist2(s, A.capital, B.capital) < 60.f * 60.f;
            if (!near) continue;

            if (s.rng.chance(0.14f * aggr)) {
                declareWar(s, a, b);
                for (int o = 1; o <= n; o++)   // đồng minh thân thiết của bên bị đánh cùng tham chiến
                    if (o != a && o != b && s.civs[o - 1].alive && s.rel[b][o] > 65 && s.rel[a][o] < 20 && !s.war[a][o] && s.rng.chance(0.5f)) {
                        declareWar(s, o, a);
                        break;
                    }
                break;
            }
        }
    }
}

// ----------------------------------------------------------------------------- giao thương
bool planRoute(Sim& s, Civ& A, Civ& B, Caravan& cv) {
    s.paths.budget = 30000;
    std::vector<int32_t> p;
    if (s.paths.astar(s.map, A.capital, B.capital, PM_LAND, 1.2f, 20000, p)) { cv.path = p; cv.sea = false; cv.startTile = A.capital; return true; }
    int ha = -1, hb = -1;
    for (const Building& b : s.blds) {
        if (!b.alive || !b.done || b.type != BLD_HARBOR) continue;
        if (b.civ == A.id && ha < 0) ha = b.tile;
        if (b.civ == B.id && hb < 0) hb = b.tile;
    }
    if (ha < 0 || hb < 0) return false;
    s.paths.budget = 60000;
    if (s.paths.astar(s.map, ha, hb, PM_SEA, 1.2f, 40000, p)) { cv.path = p; cv.sea = true; cv.startTile = ha; return true; }
    return false;
}

void trade(Sim& s) {
    const int n = (int)s.civs.size();
    for (int a = 1; a <= n; a++) {
        Civ& A = s.civs[a - 1];
        if (!A.alive) continue;
        if (A.tradeCd > 0) A.tradeCd--;
        if (A.tradeCd > 0 || (A.tradeRate <= 0 && A.pop < 30) || A.capital < 0 || s.caravans.size() > 40) continue;   // làng đủ đông tự họp chợ
        for (int b = 1; b <= n; b++) {
            if (b == a) continue;
            Civ& B = s.civs[b - 1];
            if (!B.alive || B.capital < 0 || s.rel[a][b] < -10 || s.war[a][b]) continue;
            int pick = 0;
            for (int r = R_WOOD; r < R_COUNT; r++)
                if (r != R_GOLD && A.stock[r] > 70 && A.wanted[r] <= 0 && B.wanted[r] > 0 && B.stock[r] < 50) { pick = r; break; }
            // cung cầu: chở hàng tới nơi giá cao hơn hẳn (pick = 0 là lương thực)
            bool food = false;
            if (!pick) {
                static const int res[3] = {R_WOOD, R_STONE, R_IRON};
                for (int g = GOOD_WOOD; g < GOOD_COUNT && !pick; g++)
                    if (A.stock[res[g - 1]] > 60 && frontier::price(s, b, g) > frontier::price(s, a, g) * 1.6f) pick = res[g - 1];
                food = !pick && A.food > 80 && frontier::price(s, b, GOOD_FOOD) > frontier::price(s, a, GOOD_FOOD) * 1.6f;
            }
            if (!pick && !food) continue;
            Caravan cv;
            cv.from = (uint8_t)a; cv.to = (uint8_t)b; cv.res = (uint8_t)pick;
            if (!planRoute(s, A, B, cv)) continue;
            if (cv.sea && !s.knowledge.allowsAbility(a, "ship_trade")) continue;
            const float tradeYield = std::max(0.f, 1.f + s.knowledge.modifier(a, "trade_yield"));
            float& goods = food ? A.food : A.stock[pick];
            cv.amount = std::max(0.f, std::min(30.f * tradeYield, goods - 50.f));
            goods -= cv.amount;
            cv.route = cv.path;
            cv.x = cv.startTile % s.map.w + 0.5f; cv.y = cv.startTile / s.map.w + 0.5f;
            s.caravans.push_back(std::move(cv));
            A.tradeCd = 3;
            break;
        }
    }
}

void updateCaravans(Sim& s, float dt) {
    for (int k = (int)s.caravans.size() - 1; k >= 0; k--) {
        Caravan& cv = s.caravans[k];
        float step = (cv.sea ? 7.f : 5.f) * dt;
        if (cv.sea) {
            const float shipSpeed = std::max(0.f, 1.f + s.knowledge.modifier(cv.from, "ship_speed"));
            const float currentGain = std::max(0.f, s.knowledge.modifier(cv.from, "current_gain"));
            step *= shipSpeed;
            // Hải lưu: đi xuôi dòng nhanh hơn, đi ngược dòng bị cản lại; dòng còn đẩy thuyền trôi nhẹ trên mặt nước.
            const Flow f = s.currents.flow(cv.x, cv.y, s.time);
            if (!cv.path.empty()) {
                const int nx = cv.path.back();
                const float factor = OceanCurrents::speedFactor(f, nx % s.map.w + 0.5f - cv.x, nx / s.map.w + 0.5f - cv.y);
                step *= std::max(0.f, 1.f + (factor - 1.f) * (1.f + currentGain));
            }
            const float drift = 0.45f * (1.f + currentGain);
            const float dx = cv.x + f.x * dt * drift, dy = cv.y + f.y * dt * drift;
            if (s.inMap(dx, dy) && s.map.tiles[s.tileOf(dx, dy)].height < 0) { cv.x = dx; cv.y = dy; }
        }
        while (step > 0 && !cv.path.empty()) {
            int nx = cv.path.back();
            float tx = nx % s.map.w + 0.5f, ty = nx / s.map.w + 0.5f;
            float dx = tx - cv.x, dy = ty - cv.y, d = std::sqrt(dx * dx + dy * dy);
            if (d <= step) { cv.x = tx; cv.y = ty; cv.path.pop_back(); step -= d; }
            else { cv.x += dx / d * step; cv.y += dy / d * step; step = 0; }
        }
        if (!cv.path.empty()) continue;
        Civ* A = s.civ(cv.from);
        Civ* B = s.civ(cv.to);
        if (!cv.returning) {
            if (B && B->alive) {
                if (cv.res == 0) B->food += cv.amount; else B->stock[cv.res] += cv.amount;
                // trả công bằng hàng hoá khác (hoặc vàng)
                int back = R_GOLD;
                for (int r = R_WOOD; r < R_COUNT; r++)
                    if (r != cv.res && B->stock[r] > 80 && A && A->wanted[r] > 0) { back = r; break; }
                cv.backRes = (uint8_t)back;
                cv.backAmount = std::min(20.f, B->stock[back]);
                B->stock[back] -= cv.backAmount;
                s.rel[cv.from][cv.to] = (int8_t)std::min(100, s.rel[cv.from][cv.to] + 4);
                s.rel[cv.to][cv.from] = s.rel[cv.from][cv.to];
                if (!s.metTrade[cv.from][cv.to]) {
                    s.metTrade[cv.from][cv.to] = s.metTrade[cv.to][cv.from] = 1;
                    s.log(5, "%s đổi %s lấy %s của %s", s.civName(cv.from).c_str(), cv.res ? kResNames[cv.res] : "lương thực", kResNames[cv.backRes], s.civName(cv.to).c_str());
                }
                cv.returning = true;
                std::vector<int32_t> ret(cv.route.rbegin(), cv.route.rend());
                ret.insert(ret.begin(), cv.startTile);
                cv.path = ret;
                continue;
            }
        } else if (A && A->alive) {
            A->stock[cv.backRes] += cv.backAmount;
            gatherIntel(s, cv.from, cv.to); 
        }
        s.caravans.erase(s.caravans.begin() + k);
    }
}

// ----------------------------------------------------------------------------- mỗi năm
void yearly(Sim& s) {
    const int y = s.year();
    PopSample ps;
    ps.year = y;
    for (int i = 0; i < (int)s.ag.size(); i++) ps.race[s.ag.race[i]]++;
    ps.civs = s.aliveCivs();
    s.popHist.push_back(ps);
    if (s.popHist.size() > 600) s.popHist.erase(s.popHist.begin());
    s.deathsThisYear = s.birthsThisYear = 0;

    if (y % 5 == 0) buildsys::recomputeTerritory(s);

    for (size_t ci = 0; ci < s.civs.size(); ci++) {   // chỉ số: splitCiv có thể làm vector cấp phát lại
        Civ& c = s.civs[ci];
        if (!c.alive) continue;
        const GovDef& gv = s.cfg.govs[c.gov];
        if ((y + c.id) % 6 == 0) evalGov(s, c);
        // bầu cử (Cộng hòa) / kế vị
        if (gv.electionYears > 0 && y - c.lastElection >= gv.electionYears) {
            c.lastElection = y;
            c.intel = clampf(s.cfg.races[c.race].intel + s.rng.rf(-0.15f, 0.15f), 0.05f, 1.0f);
            c.stability = std::min(100.f, c.stability + 5.f);
            s.log(3, "%s tổ chức bầu cử, lãnh đạo mới nhậm chức", s.civName(c.id).c_str());
        } else if (y - c.lastElection >= 35) {
            c.lastElection = y;
            c.intel = clampf(s.cfg.races[c.race].intel + s.rng.rf(-0.15f, 0.15f), 0.05f, 1.0f);
        }
        // ly khai khi mất ổn định
        if (c.pop >= 25 && c.stability < 30) {
            float p = std::max(gv.civilWar, 0.12f) * 0.3f * (30.f - c.stability) / 30.f;
            if (s.rng.chance(p)) splitCiv(s, c);
        }
    }
    diplomacy(s);
    trade(s);
}

}  // namespace

// ------------------------------------------------------------------------------ update
void updateMarchRoutes(Sim& s, float dt) {
    for (MarchRoute& mr : s.marchRoutes) {
        Civ* A = s.civ(mr.fromCiv);
        Civ* B = s.civ(mr.toCiv);
        if (!A || !A->alive || !B || !B->alive || !s.war[mr.fromCiv][mr.toCiv]) {
            mr.active = false;
            continue;
        }
        // Cập nhật đích nếu thủ đô B di chuyển
        if (B->capital >= 0 && B->capital != mr.toTile) {
            mr.toTile = B->capital;
            s.paths.budget = 40000;
            mr.path.clear();
            s.paths.astar(s.map, mr.fromTile, mr.toTile, PM_LAND, 1.2f, 30000, mr.path);
            if (!mr.path.empty()) std::reverse(mr.path.begin(), mr.path.end());
        }
        mr.progress = std::fmod(mr.progress + dt * 0.25f, 1.f);
    }
    s.marchRoutes.erase(std::remove_if(s.marchRoutes.begin(), s.marchRoutes.end(),
        [](const MarchRoute& r) { return !r.active; }), s.marchRoutes.end());
}

void update(Sim& s, float dt) {
    s.tEcon += dt; s.tPlan += dt; s.tFound += dt;
    if (s.tEcon >= 1.0f) { s.tEcon -= 1.0f; econ(s); updateOccupations(s, 1.0f); }
    if (s.tPlan >= 1.5f) {
        s.tPlan -= 1.5f;
        for (Civ& c : s.civs) if (c.alive) buildsys::plan(s, c);
    }
    if (s.tFound >= 2.0f) { s.tFound -= 2.0f; foundCivs(s); }
    int y = s.year();
    while (s.lastYear < y) { s.lastYear++; yearly(s); }
    updateCaravans(s, dt);
    updateMarchRoutes(s, dt);
    naval::update(s, dt);
}

}  // namespace civsys
}  // namespace wb
