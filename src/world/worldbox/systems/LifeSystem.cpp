#include "systems/LifeSystem.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "systems/AgentAI.hpp"
#include "systems/CivSystem.hpp"
#include "systems/Sim.hpp"

namespace wb {
namespace life {
namespace {

constexpr int kWorldSoftCap = 2600;   // giữ mô phỏng mượt; quá mức này sinh chậm dần rồi ngừng
constexpr int kCampSize = 24;         // làng nhỏ luôn được sinh dù chưa đủ nhà

float fertileMaxAge(const RaceDef& r) { return std::max(kReproductiveEndAge, r.lifespan * 0.68f); }

int randomHouse(Sim& s, const Civ& c) {
    if ((int)s.cache.size() < c.id || s.cache[c.id - 1].houses.empty()) return -1;
    const auto& h = s.cache[c.id - 1].houses;
    return h[s.rng.range(0, (int)h.size())];
}

void births(Sim& s) {
    const int n = (int)s.civs.size();
    std::vector<std::vector<int>> parents(n + 1);
    std::vector<int> pop(n + 1, 0);
    int bands[RACE_COUNT] = {0};
    std::vector<int> bandAdults[RACE_COUNT];
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if ((s.ag.flags[i] & F_DEAD) || s.ag.controllerId[i]) continue;   // agent nhiệm vụ không tính
        const int c = s.ag.civ[i], r = s.ag.race[i];
        const bool fertile = s.ag.age[i] >= kReproductiveStartAge && s.ag.age[i] <= fertileMaxAge(s.cfg.races[r]);
        if (c > 0 && c <= n) {
            pop[c]++;
            if (fertile) parents[c].push_back(i);
        } else if (c == 0) {
            bands[r]++;
            if (fertile) bandAdults[r].push_back(i);
        }
    }
    const int world = (int)s.ag.size();
    const float crowd = clampf((kWorldSoftCap - world) / (kWorldSoftCap * 0.35f), 0.f, 1.f);
    const float years = 1.0f / s.cfg.yearSeconds;   // hàm chạy mỗi 1 giây

    for (Civ& c : s.civs) {
        if (!c.alive || parents[c.id].size() < 2) continue;
        const RaceDef& rd = s.cfg.races[c.race];
        CivExtra& x = s.extra[c.id];
        const int p = pop[c.id];
        const int room = std::max(c.capacity, kCampSize) - p;
        if (room <= 0) { x.birthAcc = 0; continue; }
        const float bio = c.capital >= 0 ? std::max(0.6f, rd.biomeBirth[s.map.tiles[c.capital].biome]) : 1.f;
        const float food = c.starving ? 0.15f : clampf(c.food / std::max(20.f, p * 0.5f), 0.4f, 1.f);
        const float tech = clampf(1.f + s.knowledge.modifier(c.id, "birth_rate"), 1.f, 1.35f);
        const float golden = x.goldenYears > 0 ? 1.3f : 1.f;
        const float recovery = p < kCampSize ? 1.8f : 1.f;
        const float longLived = std::sqrt(80.f / std::max(40.f, rd.lifespan));
        x.birthAcc += parents[c.id].size() * 0.085f * rd.birth * bio * food * tech * golden * recovery * longLived *
                      (p < kCampSize ? 1.f : crowd) * clampf(room / std::max(4.f, c.capacity * 0.2f), 0.25f, 1.f) * years;
        int made = 0;
        while (x.birthAcc >= 1.f && made < room) {
            x.birthAcc -= 1.f;
            const int mother = parents[c.id][s.rng.range(0, (int)parents[c.id].size())];
            int house = randomHouse(s, c);
            float bx = s.ag.x[mother], by = s.ag.y[mother];
            if (house >= 0) { bx = s.blds[house].tile % s.map.w + 0.5f; by = s.blds[house].tile / s.map.w + 0.5f; }
            const int child = agentsys::spawn(s, c.race, bx, by, c.id, 0.f);
            s.ag.home[child] = house;
            s.birthsThisYear++;
            c.food = std::max(0.f, c.food - 1.5f);
            made++;
        }
    }
    // người du mục (chưa lập quốc) cũng sinh con để không tàn lụi
    for (int r = 0; r < RACE_COUNT; r++) {
        if (bandAdults[r].size() < 2 || bands[r] >= 20) continue;
        if (!s.rng.chance(bandAdults[r].size() * 0.06f * s.cfg.races[r].birth * years)) continue;
        const int m = bandAdults[r][s.rng.range(0, (int)bandAdults[r].size())];
        agentsys::spawn(s, r, s.ag.x[m], s.ag.y[m], 0, 0.f);
        s.birthsThisYear++;
    }
}

bool freeSite(Sim& s, int x, int y) {
    if (!s.map.in(x, y)) return false;
    const int t = s.map.idx(x, y);
    const Tile& tl = s.map.tiles[t];
    if (tl.height < 2 || tl.height > 60 || tl.biome == B_VOLCANIC || tl.resource != R_NONE ||
        tl.ownerCivId != 0 || s.map.bldAt[t] >= 0 || s.map.fire[t]) return false;
    for (int dy = -7; dy <= 7; dy += 7)
        for (int dx = -7; dx <= 7; dx += 7)
            if (s.map.in(x + dx, y + dy) && s.map.tiles[s.map.idx(x + dx, y + dy)].ownerCivId != 0) return false;
    return true;
}

// Tộc đã biến mất: một đoàn du mục mới từ phương xa tới.
void renew(Sim& s) {
    if (!s.autoRenew) return;
    int have[RACE_COUNT] = {0};
    for (int i = 0; i < (int)s.ag.size(); i++) if (!(s.ag.flags[i] & F_DEAD) && !s.ag.controllerId[i]) have[s.ag.race[i]]++;
    for (int r = 0; r < RACE_COUNT; r++) {
        if (have[r] >= 4) continue;
        for (int t = 0; t < 400; t++) {
            const int x = s.rng.range(8, s.map.w - 8), y = s.rng.range(8, s.map.h - 8);
            if (!freeSite(s, x, y)) continue;
            for (int k = 0; k < 8; k++) agentsys::spawn(s, r, x + s.rng.rf(0.2f, 0.8f), y + s.rng.rf(0.2f, 0.8f), 0, s.rng.rf(18, 30));
            s.log(3, "Một đoàn %s du mục xuất hiện tại (%d, %d)", s.cfg.races[r].name.c_str(), x, y);
            break;
        }
    }
}

void colonize(Sim& s, int civId) {
    Civ* c = s.civ(civId);
    if (!c || c->pop < 90 || c->atWar || c->capital < 0 || s.aliveCivs() >= 18 || s.civs.size() >= 240) return;
    const int cx = c->capital % s.map.w, cy = c->capital / s.map.w, race = c->race;
    for (int t = 0; t < 120; t++) {
        const float a = s.rng.f() * 6.2831853f, d = s.rng.rf(30, 80);
        const int x = cx + (int)(std::cos(a) * d), y = cy + (int)(std::sin(a) * d);
        if (!freeSite(s, x, y)) continue;
        std::vector<int> settlers;
        for (int i = 0; i < (int)s.ag.size() && settlers.size() < 14; i++)
            if (s.ag.civ[i] == civId && s.ag.role[i] == ROLE_WORKER && !s.ag.controllerId[i] &&
                !(s.ag.flags[i] & F_DEAD) && s.ag.age[i] >= kAdultAge) settlers.push_back(i);
        if (settlers.size() < 10) return;
        for (int i : settlers) {
            s.ag.x[i] = x + s.rng.rf(0.2f, 0.8f); s.ag.y[i] = y + s.rng.rf(0.2f, 0.8f);
            s.ag.path[i].clear(); s.ag.goal[i] = -1; s.ag.target[i] = -1; s.ag.home[i] = -1; s.ag.state[i] = S_IDLE;
        }
        const int id = civsys::foundAt(s, race, s.map.idx(x, y), settlers);   // có thể cấp phát lại s.civs
        if (!id) return;
        s.knowledge.inherit(id, civId, 0.5f);
        Civ& nc = s.civs[id - 1];
        const Civ& mother = s.civs[civId - 1];
        nc.era = mother.era; nc.equipTier = mother.equipTier; nc.discovered = mother.discovered; nc.food = 120; nc.stock[R_WOOD] = 80;
        s.rel[id][civId] = s.rel[civId][id] = 70;
        s.log(3, "%s lập thuộc địa: %s", s.civName(civId).c_str(), s.civName(id).c_str());
        s.map.ownerDirty = true;
        return;
    }
}

void plague(Sim& s, Civ& c) {
    const float care = std::min(0.6f, 0.15f * c.bcount[BLD_TEMPLE] + s.knowledge.modifier(c.id, "old_age_resistance") * 2.f);
    const float rate = s.rng.rf(0.07f, 0.16f) * (1.f - care);
    int dead = 0;
    for (int i = 0; i < (int)s.ag.size(); i++)
        if (s.ag.civ[i] == c.id && !s.ag.controllerId[i] && !(s.ag.flags[i] & F_DEAD) && s.rng.chance(rate)) { agentsys::kill(s, i); dead++; }
    c.stability = std::max(0.f, c.stability - 8.f);
    if (dead) s.log(1, "Dịch bệnh ở %s cướp đi %d người", s.civName(c.id).c_str(), dead);
}

void society(Sim& s) {
    for (size_t k = 0; k < s.civs.size(); k++) {
        Civ& c = s.civs[k];
        if (!c.alive) continue;
        CivExtra& x = s.extra[c.id];
        x.veterancy *= 0.97f;
        if (x.goldenYears > 0) x.goldenYears--;
        else if (c.stability > 76 && c.pop >= 40 && c.food > c.pop * 0.5f && !c.atWar && s.rng.chance(0.025f)) {
            x.goldenYears = 12;
            s.log(2, "%s bước vào thời hoàng kim", s.civName(c.id).c_str());
        }
        if (c.pop >= 150 && s.rng.chance(0.002f + 0.004f * std::min(1.f, c.pop / 600.f))) plague(s, c);
        // giao lưu tri thức: học từ láng giềng thân thiện đi trước
        if (c.era + 1 < kEraCount) {
            // đoàn thợ mỏ / thương nhân đi xa mang về nguyên liệu lên kỷ nguyên khi mỏ ở ngoài tầm với
            const EraDef& ne = s.cfg.eras[c.era + 1];
            if (c.research >= ne.points && (c.discovered & (1 << ne.material)) && c.stock[ne.material] < ne.materialCost)
                c.stock[ne.material] += 1.0f + c.pop * 0.02f;
            for (const Civ& o : s.civs)
                if (o.alive && o.id != c.id && o.era > c.era && !s.war[c.id][o.id] && s.rel[c.id][o.id] > 25) {
                    c.research = std::min(s.cfg.eras[c.era + 1].points, c.research + 1.5f * (o.era - c.era));
                    break;
                }
            const float boost = (x.goldenYears > 0 ? 3.f : 0.f) + std::min(4.f, c.scholars * 0.15f);
            c.research = std::min(s.cfg.eras[c.era + 1].points, c.research + boost);
        }
    }
    const int y = s.year();
    const int n = (int)s.civs.size();
    for (int id = 1; id <= n; id++)
        if ((y + id * 7) % 25 == 0 && s.civs[id - 1].alive && s.rng.chance(0.6f)) colonize(s, id);
    if (y % 10 == 0) renew(s);
}

}  // namespace

void onWarDeclared(Sim& s, int a, int b) {
    s.extra[a].musterUntil = s.extra[b].musterUntil = (float)s.time + 18.f;
}

void update(Sim& s, float dt) {
    s.tLife += dt;
    if (s.tLife >= 1.0f) { s.tLife -= 1.0f; births(s); }
    while (s.lifeYear < s.year()) { s.lifeYear++; society(s); }
}

}  // namespace life
}  // namespace wb
