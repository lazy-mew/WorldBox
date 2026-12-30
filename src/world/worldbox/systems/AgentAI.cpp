#include "systems/AgentAI.hpp"

#include "systems/BuildSystem.hpp"
#include "systems/TerrainGen.hpp"
#include "systems/WeaponSystem.hpp"

#include "systems/FrontierSystem.hpp"
#include "systems/CivSystem.hpp"

namespace wb {
namespace agentsys {

namespace {

constexpr float kChildAge = kAdultAge;

inline const RaceDef& RD(const Sim& s, int i) { return s.cfg.races[s.ag.race[i]]; }
inline int tileAt(const Sim& s, int i) {
    int x = std::clamp((int)s.ag.x[i], 0, s.map.w - 1), y = std::clamp((int)s.ag.y[i], 0, s.map.h - 1);
    return s.map.idx(x, y);
}
inline float distTo(const Sim& s, int i, int tile) {
    float dx = (tile % s.map.w + 0.5f) - s.ag.x[i], dy = (tile / s.map.w + 0.5f) - s.ag.y[i];
    return std::sqrt(dx * dx + dy * dy);
}
inline int carryCap(const Civ* c) { return 5 + (c ? c->era : 0); }

// Thời gian cơ bản (giây) để khai thác 1 đơn vị
float baseGatherTime(int res) {
    switch (res) {
        case R_WOOD: return 1.0f;
        case R_STONE: return 1.7f;
        case R_IRON: return 1.9f;
        case R_GOLD: return 2.2f;
        case R_GEMS: return 2.2f;
        case R_DIAMOND: return 2.8f;
        case R_TITANIUM: return 3.3f;
        default: return 1.5f;
    }
}

// Yêu cầu đường đi: tính ngay nếu còn ngân sách A* của tick này, nếu không chờ tick sau.
// Mức thông minh quyết định chất lượng đường đi: thông minh cao -> A* tối ưu, thấp -> tham lam, nhanh nhưng vòng vèo.
bool requestPath(Sim& s, int i, int goalTile, float intel) {
    Agents& A = s.ag;
    A.goal[i] = goalTile;
    A.path[i].clear();
    if (s.paths.budget <= 0) { A.flags[i] |= F_NEEDPATH; return true; }
    A.flags[i] &= ~F_NEEDPATH;
    float hw = 1.0f + (1.0f - intel) * 1.8f;
    int cap = 300 + (int)(intel * 3500);
    bool ok = s.paths.astar(s.map, tileAt(s, i), goalTile, PM_LAND, hw, cap, A.path[i]);
    if (!ok && A.path[i].empty()) { A.goal[i] = -1; return false; }
    return true;
}

bool passableTile(const Sim& s, int t) { return tileCost(s.map.tiles[t], PM_LAND) > 0; }

// Đi lang thang vài ô quanh một điểm (không dùng A*, rẻ)
void wander(Sim& s, int i, float cx, float cy, float radius) {
    Agents& A = s.ag;
    for (int k = 0; k < 4; k++) {
        float nx = cx + s.rng.rf(-radius, radius), ny = cy + s.rng.rf(-radius, radius);
        if (!s.inMap(nx, ny)) continue;
        int t = s.tileOf(nx, ny);
        if (!passableTile(s, t) || s.map.tiles[t].height < 0) continue;
        A.path[i].assign(1, t);
        A.goal[i] = -1;
        return;
    }
}

int findResource(Sim& s, int i, int res, int radius, int civId) {
    const WorldMap& m = s.map;
    int x0 = (int)s.ag.x[i], y0 = (int)s.ag.y[i];
    for (int r = 0; r <= radius; r++) {
        for (int dy = -r; dy <= r; dy++) {
            int y = y0 + dy;
            if (y < 0 || y >= m.h) continue;
            bool edge = (dy == -r || dy == r);
            int step = edge ? 1 : 2 * r;
            if (step == 0) step = 1;
            for (int dx = -r; dx <= r; dx += step) {
                int x = x0 + dx;
                if (x < 0 || x >= m.w) continue;
                int t = y * m.w + x;
                const Tile& tl = m.tiles[t];
                if (tl.resource != res) continue;
                if (tl.ownerCivId != 0 && tl.ownerCivId != civId) continue;
                if (!passableTile(s, t) || m.fire[t]) continue;
                return t;
            }
        }
    }
    return -1;
}

int findAnimal(Sim& s, int i, float radius) {
    float px = s.ag.x[i], py = s.ag.y[i];
    int best = -1;
    float bd = radius * radius;
    for (int ai = 0; ai < (int)s.animals.size(); ai++) {
        const Animal& a = s.animals[ai];
        float dx = a.x - px, dy = a.y - py, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = ai; }
    }
    return best;
}

int chooseResource(Sim& s, int i, const Civ& c) {
    int best = 0;
    float bw = 0;
    for (int r = R_WOOD; r < R_COUNT; r++) {
        if (s.cfg.gatherEra[r] > c.era + 1) continue;   // được phép khai thác vật liệu của kỷ nguyên kế tiếp để nghiên cứu
        float w = c.wanted[r];
        if (w <= 0) continue;
        if (s.ag.race[i] == RACE_DWARF && r >= R_STONE) w *= 1.4f;
        if (s.ag.race[i] == RACE_ELF && r == R_WOOD) w *= 1.4f;
        w *= s.rng.rf(0.8f, 1.2f);
        if (w > bw) { bw = w; best = r; }
    }
    return best;
}

void discover(Sim& s, int i, Civ& c) {
    float px = s.ag.x[i], py = s.ag.y[i];
    for (int k = 0; k < 14; k++) {
        float nx = px + s.rng.rf(-9, 9), ny = py + s.rng.rf(-9, 9);
        if (!s.inMap(nx, ny)) continue;
        int res = s.map.tiles[s.tileOf(nx, ny)].resource;
        if (res) c.discovered |= (uint8_t)(1 << res);
    }
}

int nearestDropoff(const Sim& s, int i, const Civ& c) {
    const CivCache& cc = s.cache[c.id - 1];
    int best = -1;
    float bd = 1e18f;
    auto consider = [&](const std::vector<int32_t>& buildings) {
        for (int bi : buildings) {
            if (!s.blds[bi].alive || s.blds[bi].done == false) continue;
            if (s.blds[bi].type != BLD_STORAGE) continue;
            float dx = (s.blds[bi].tile % s.map.w) - s.ag.x[i], dy = (s.blds[bi].tile / s.map.w) - s.ag.y[i];
            float d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = bi; }
        }
    };
    consider(cc.dropoffs);
    if (best >= 0) return best;
    for (int bi : cc.dropoffs) {
        float dx = (s.blds[bi].tile % s.map.w) - s.ag.x[i], dy = (s.blds[bi].tile / s.map.w) - s.ag.y[i];
        float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = bi; }
    }
    return best;
}

int pickHome(Sim& s, int i, const Civ& c) {
    const CivCache& cc = s.cache[c.id - 1];
    if (cc.houses.empty()) return -1;
    // chọn ngẫu nhiên vài nhà, lấy nhà gần nhất còn chỗ (xấp xỉ, rẻ)
    int best = -1;
    float bd = 1e18f;
    for (int k = 0; k < 4; k++) {
        int bi = cc.houses[s.rng.range(0, (int)cc.houses.size())];
        float dx = (s.blds[bi].tile % s.map.w) - s.ag.x[i], dy = (s.blds[bi].tile / s.map.w) - s.ag.y[i];
        float d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = bi; }
    }
    return best;
}

int findBuildingToEnter(Sim& s, int i, const Civ& c) {
    Agents& A = s.ag;
    const bool soldier = A.role[i] == ROLE_SOLDIER;
    int best = -1;
    float bestDistance = 12.0f * 12.0f;
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        const Building& b = s.blds[bi];
        if (!b.alive || !b.done || b.civ != c.id) continue;
        const bool military = buildsys::isMilitaryBuilding(s.cfg, b.type);
        if (soldier ? !military : military) continue;
        if (buildsys::occupiedCount(s, bi) >= buildsys::buildingCapacity(s.cfg.blds[b.type])) continue;
        float dx = (b.tile % s.map.w + 0.5f) - A.x[i];
        float dy = (b.tile / s.map.w + 0.5f) - A.y[i];
        float d = dx * dx + dy * dy;
        if (d < bestDistance) { bestDistance = d; best = bi; }
    }
    return best;
}

void enterBuilding(Sim& s, int i, int bi) {
    Agents& A = s.ag;
    if (bi < 0 || bi >= (int)s.blds.size()) return;
    const Building& b = s.blds[bi];
    if (!b.alive || !b.done) return;
    if (buildsys::occupiedCount(s, bi) >= buildsys::buildingCapacity(s.cfg.blds[b.type])) return;
    A.x[i] = b.tile % s.map.w + 0.5f;
    A.y[i] = b.tile / s.map.w + 0.5f;
    A.path[i].clear();
    A.goal[i] = -1;
    A.target[i] = bi;
    A.state[i] = S_INSIDE;
    A.timer[i] = s.rng.rf(6.0f, 18.0f);
}

// Tìm kẻ địch (cư dân của vương quốc đang giao chiến) gần nhất
int findEnemy(Sim& s, int i, float radius) {
    int myCiv = s.ag.civ[i];
    if (myCiv == 0) return -1;
    int best = -1;
    float bd = radius * radius;
    float px = s.ag.x[i], py = s.ag.y[i];
    s.sh.query(px, py, radius, [&](int j) {
        if (s.ag.flags[j] & F_DEAD) return;
        if (s.ag.state[j] == S_INSIDE) return;
        int cj = s.ag.civ[j];
        if (cj == 0 || !s.war[myCiv][cj]) return;
        float dx = s.ag.x[j] - px, dy = s.ag.y[j] - py, d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = j; }
    });
    return best;
}

// Dịch chuyển trực tiếp về phía một điểm (dùng khi áp sát kẻ địch), có trượt theo trục khi bị chặn.
void stepToward(Sim& s, int i, float tx, float ty, float dt) {
    Agents& A = s.ag;
    const Tile& cur = s.map.tiles[tileAt(s, i)];
    float sp = RD(s, i).speed * tileSpeed(cur) * (A.buff[i] > 0 ? 1.15f : 1.0f) * dt;
    float dx = tx - A.x[i], dy = ty - A.y[i], d = std::sqrt(dx * dx + dy * dy);
    if (d < 1e-4f) return;
    float nx = A.x[i] + dx / d * std::min(sp, d), ny = A.y[i] + dy / d * std::min(sp, d);
    auto ok = [&](float x, float y) { return s.inMap(x, y) && passableTile(s, s.tileOf(x, y)); };
    if (ok(nx, ny)) { A.x[i] = nx; A.y[i] = ny; }
    else if (ok(nx, A.y[i])) A.x[i] = nx;
    else if (ok(A.x[i], ny)) A.y[i] = ny;
}

// Bước đi tiếp theo cho quân đội đang hành quân tới warTarget
void marchStep(Sim& s, int i, Civ& c) {
    Agents& A = s.ag;
    int here = tileAt(s, i);
    int nxt = -1;
    if (c.intel >= 0.55f) {   // lãnh đạo đủ thông minh -> Flow Field dùng chung cho cả đội quân
        FlowField* ff = s.getFlow(c.warTarget, PM_LAND);
        if (ff) nxt = ff->next(s.map, here);
    }
    if (nxt < 0) {            // lãnh đạo kém thông minh -> đi thẳng, vấp địa hình thì mò mẫm
        int hx = here % s.map.w, hy = here / s.map.w;
        int tx = c.warTarget % s.map.w, ty = c.warTarget / s.map.w;
        int sx = (tx > hx) - (tx < hx), sy = (ty > hy) - (ty < hy);
        int cand[3][2] = {{sx, sy}, {sx, 0}, {0, sy}};
        for (auto& cd : cand) {
            if (!cd[0] && !cd[1]) continue;
            int nx = hx + cd[0], ny = hy + cd[1];
            if (s.map.in(nx, ny) && passableTile(s, s.map.idx(nx, ny))) { nxt = s.map.idx(nx, ny); break; }
        }
        if (nxt < 0) {
            int rx = hx + s.rng.range(-1, 2), ry = hy + s.rng.range(-1, 2);
            if (s.map.in(rx, ry) && passableTile(s, s.map.idx(rx, ry))) nxt = s.map.idx(rx, ry);
        }
    }
    if (nxt >= 0) A.path[i].assign(1, nxt);
}

void attackBuildingNear(Sim& s, int i, Civ& c, float dt) {
    (void)dt;
    Agents& A = s.ag;
    int hx = (int)A.x[i], hy = (int)A.y[i];
    for (int dy = -2; dy <= 2; dy++)
        for (int dx = -2; dx <= 2; dx++) {
            int x = hx + dx, y = hy + dy;
            if (!s.map.in(x, y)) continue;
            int bi = s.map.bldAt[s.map.idx(x, y)];
            if (bi < 0) continue;
            Building& b = s.blds[bi];
            if (!b.alive || !s.war[c.id][b.civ]) continue;
            if (A.cool[i] > 0) return;
            float dmg = RD(s, i).attack * weapons::attackPower(s, i) * 2.5f * (A.buff[i] > 0 ? 1.25f : 1.0f);
            b.hp -= dmg;
            A.cool[i] = 0.9f;
            if (b.hp <= 0) buildsys::destroy(s, bi, c.id);
            return;
        }
}

}  // namespace

// ----------------------------------------------------------------------------- spawn / kill
int spawn(Sim& s, int race, float x, float y, int civ, float age) {
    Agents& A = s.ag;
    int i = A.add();
    A.x[i] = x; A.y[i] = y;
    A.race[i] = (uint8_t)race;
    A.civ[i] = (uint8_t)civ;
    A.hp[i] = s.cfg.races[race].hp;
    A.age[i] = age;
    A.think[i] = s.rng.rf(0, 0.6f);
    A.state[i] = S_IDLE; A.role[i] = ROLE_WORKER;
    A.target[i] = -1; A.home[i] = -1; A.goal[i] = -1;
    A.carryRes[i] = 0; A.flags[i] = 0;
    A.visitedCiv[i] = 0;
    return i;
}

void kill(Sim& s, int i) {
    Agents& A = s.ag;
    if (A.flags[i] & F_DEAD) return;
    A.flags[i] |= F_DEAD;
    s.deathsThisYear++;
    Civ* c = s.civ(A.civ[i]);
    if (c) { c->casualties++; if (c->atWar) c->weariness += 0.5f; }
}

void sweepDead(Sim& s) {
    Agents& A = s.ag;
    for (int i = (int)A.size() - 1; i >= 0; i--)
        if (A.flags[i] & F_DEAD) A.removeSwap(i);
}

// ----------------------------------------------------------------------------- FSM: quyết định
namespace {

void thinkChild(Sim& s, int i, Civ* c) {
    Agents& A = s.ag;
    if (c && A.home[i] >= 0 && A.home[i] < (int)s.blds.size() && s.blds[A.home[i]].alive) {
        int t = s.blds[A.home[i]].tile;
        wander(s, i, t % s.map.w + 0.5f, t / s.map.w + 0.5f, 3.0f);
    } else {
        wander(s, i, A.x[i], A.y[i], 2.0f);
        if (c) A.home[i] = pickHome(s, i, *c);
    }
}

void thinkHomeless(Sim& s, int i) {
    Agents& A = s.ag;
    int owner = s.map.tiles[tileAt(s, i)].ownerCivId;
    if (owner > 0 && s.civ(owner) && s.civ(owner)->alive) {   // lạc vào lãnh thổ có chủ -> nhập tịch
        A.civ[i] = (uint8_t)owner;
        return;
    }
    wander(s, i, A.x[i], A.y[i], 5.0f);
}

void gotoState(Sim& s, int i, AState st) {
    s.ag.state[i] = st;
    s.ag.think[i] = 0.05f;
}

void rebalanceRole(Sim& s, int i, Civ& c) {
    Agents& A = s.ag;
    uint8_t& role = A.role[i];
    if (role == ROLE_WORKER) {
        const float foodSecurity = c.starving ? 0.15f : (c.food < c.pop * 0.15f ? 0.65f : 1.0f);
        const float recruitmentRate = s.cfg.govs[c.gov].recruit *
            (1.0f + s.knowledge.modifier(c.id, "recruit_speed")) *
            (0.75f + 0.25f * c.intel) * foodSecurity;
        if (c.needSoldiers > 0 && s.rng.chance(clampf(0.12f * recruitmentRate, 0.02f, 0.45f)) &&
            weapons::enlist(s, i, c)) {
            role = ROLE_SOLDIER;
            c.needSoldiers--;
        }
        else if (c.needScholars > 0 && s.rng.chance(0.4f)) { role = ROLE_SCHOLAR; c.needScholars--; }
    } else if (role == ROLE_SOLDIER) {
        if (c.needSoldiers < -1 && s.rng.chance(0.2f)) {
            role = ROLE_WORKER; c.needSoldiers++;
            A.soldierClass[i] = UNIT_NONE; A.weaponType[i] = WEAPON_NONE;
            A.soldierTier[i] = 0; A.armorTier[i] = 0;
        }
    } else if (role == ROLE_SCHOLAR) {
        if (c.needScholars < -1 && s.rng.chance(0.2f)) { role = ROLE_WORKER; c.needScholars++; }
    }
}

void thinkIdle(Sim& s, int i, Civ& c) {
    Agents& A = s.ag;
    const RaceDef& rd = RD(s, i);
    rebalanceRole(s, i, c);
    if (A.home[i] < 0 || A.home[i] >= (int)s.blds.size() || !s.blds[A.home[i]].alive) A.home[i] = pickHome(s, i, c);
    discover(s, i, c);

    // --- LÍNH
    if (A.role[i] == ROLE_SOLDIER) {
        int enemy = findEnemy(s, i, 9.0f);
        if (enemy >= 0) { A.target[i] = enemy; gotoState(s, i, S_FIGHT); return; }
        if (c.atWar && c.warTarget >= 0 && c.soldiers >= 3 && s.time >= s.extra[c.id].musterUntil && A.hp[i] >= rd.hp * 0.6f) { A.target[i] = -1; gotoState(s, i, S_FIGHT); return; }
        if (A.soldierClass[i] == UNIT_ROYAL_GUARD && c.capital >= 0) {
            wander(s, i, c.capital % s.map.w + 0.5f, c.capital / s.map.w + 0.5f, 2.5f);
            return;
        }
        if (!c.atWar && s.rng.chance(0.02f)) {
            int animal = findAnimal(s, i, 14.f);
            if (animal >= 0) {
                A.target[i] = animal;
                gotoState(s, i, S_HUNT);
                requestPath(s, i, s.tileOf(s.animals[animal].x, s.animals[animal].y), rd.intel);
                return;
            }
        }
        if (!c.atWar && s.rng.chance(0.035f)) {
            int bi = findBuildingToEnter(s, i, c);
            if (bi >= 0) {
                A.target[i] = bi;
                gotoState(s, i, S_ENTER);
                requestPath(s, i, s.blds[bi].tile, rd.intel);
                return;
            }
        }
        if (c.capital >= 0) wander(s, i, c.capital % s.map.w + 0.5f, c.capital / s.map.w + 0.5f, 6.0f + std::sqrt((float)c.pop));
        return;
    }
    // --- NHÀ NGHIÊN CỨU
    if (A.role[i] == ROLE_SCHOLAR) {
        const CivCache& cc = s.cache[c.id - 1];
        int pick = -1;
        float bd = 1e18f;
        for (int bi : cc.research) {
            if (s.blds[bi].slots >= 5) continue;
            float dx = (s.blds[bi].tile % s.map.w) - A.x[i], dy = (s.blds[bi].tile / s.map.w) - A.y[i];
            float d = dx * dx + dy * dy;
            if (d < bd) { bd = d; pick = bi; }
        }
        if (pick >= 0) {
            A.target[i] = pick;
            A.state[i] = S_WORK;
            requestPath(s, i, s.blds[pick].tile, rd.intel);
            return;
        }
        A.role[i] = ROLE_WORKER;
    }
    // --- THỢ: xây dựng
    {
        const CivCache& cc = s.cache[c.id - 1];
        int pick = -1;
        float bd = 1e18f;
        for (int bi : cc.sites) {
            const Building& b = s.blds[bi];
            if (b.workers >= 3) continue;
            float dx = (b.tile % s.map.w) - A.x[i], dy = (b.tile / s.map.w) - A.y[i];
            float d = dx * dx + dy * dy + b.workers * 40.0f;
            if (d < bd) { bd = d; pick = bi; }
        }
        if (pick >= 0 && bd < 70.0f * 70.0f) {
            s.blds[pick].workers++;
            A.target[i] = pick;
            A.state[i] = S_BUILD;
            requestPath(s, i, s.blds[pick].tile, rd.intel);
            return;
        }
    }
    if (s.rng.chance(0.025f)) {
        int animal = findAnimal(s, i, 18.f);
        if (animal >= 0) {
            A.target[i] = animal;
            gotoState(s, i, S_HUNT);
            requestPath(s, i, s.tileOf(s.animals[animal].x, s.animals[animal].y), rd.intel);
            return;
        }
    }
    // Dân thường nghỉ trong công trình phi quân sự; lính được xử lý ở nhánh riêng.
    if (!c.atWar && s.rng.chance(0.025f)) {
        int bi = findBuildingToEnter(s, i, c);
        if (bi >= 0) {
            A.target[i] = bi;
            gotoState(s, i, S_ENTER);
            requestPath(s, i, s.blds[bi].tile, rd.intel);
            return;
        }
    }
    // --- khai thác
    int res = chooseResource(s, i, c);
    if (res) {
        int radius = (res >= R_GOLD) ? 38 : 18;
        int t = findResource(s, i, res, radius, c.id);
        if (t >= 0) {
            A.target[i] = t;
            A.carryRes[i] = (uint8_t)res;
            A.state[i] = S_GATHER;
            A.work[i] = baseGatherTime(res);
            requestPath(s, i, t, rd.intel);
            return;
        }
    }
    // --- thám hiểm tìm khoáng sản kỷ nguyên kế tiếp
    if (c.era < kEraCount - 1 && c.capital >= 0) {
        uint8_t mat = s.cfg.eras[c.era + 1].material;
        if (!(c.discovered & (1 << mat)) && s.rng.chance(0.18f + 0.2f * rd.intel)) {
            float ang = s.rng.f() * 6.2831853f, r = s.rng.rf(14, 50);
            int cx = c.capital % s.map.w, cy = c.capital / s.map.w;
            int gx = cx + (int)(std::cos(ang) * r), gy = cy + (int)(std::sin(ang) * r);
            if (s.map.in(gx, gy)) {
                int t = s.map.idx(gx, gy);
                if (passableTile(s, t) && s.map.tiles[t].height >= 0) {
                    requestPath(s, i, t, rd.intel);
                    return;
                }
            }
        }
    }
    // --- Yêu tinh tự trồng cây ở Rừng nhiệt đới
    if (rd.plantsTrees) {
        int t = tileAt(s, i);
        Tile& tl = s.map.tiles[t];
        if (tl.biome == B_JUNGLE && tl.resource == R_NONE && s.map.bldAt[t] < 0 && s.rng.chance(0.25f)) {
            terrain::placeResource(tl, R_WOOD);
            s.map.markDirty(t);
        }
    }
    if (c.capital >= 0 && s.rng.chance(0.5f)) wander(s, i, A.x[i], A.y[i], 4.0f);
    else wander(s, i, A.x[i], A.y[i], 3.0f);
}

void arriveReturn(Sim& s, int i, Civ& c) {
    Agents& A = s.ag;
    int r = A.carryRes[i];
    int bi = A.target[i];
    if (r > 0 && A.carry[i] > 0) {
        if (bi >= 0 && bi < (int)s.blds.size() && s.blds[bi].alive &&
            s.blds[bi].type == BLD_STORAGE) {
            buildsys::addToStorage(s, bi, r, A.carry[i]);
        } else {
            c.stock[r] = std::max(0.f, c.stock[r] + A.carry[i]);
        }
    }
    A.carry[i] = 0;
    gotoState(s, i, S_IDLE);
}

void thinkState(Sim& s, int i, Civ& c) {
    Agents& A = s.ag;
    const RaceDef& rd = RD(s, i);

    // người không phải lính thấy kẻ địch -> bỏ chạy
    if (c.atWar && A.role[i] != ROLE_SOLDIER && A.state[i] != S_FLEE) {
        int enemy = findEnemy(s, i, 5.0f);
        if (enemy >= 0) {
            if (c.capital >= 0) requestPath(s, i, c.capital, rd.intel);
            A.state[i] = S_FLEE; A.timer[i] = 5.0f; A.carry[i] = 0;
            return;
        }
    }

    if (A.role[i] == ROLE_SOLDIER && A.state[i] == S_FIGHT && A.hp[i] < rd.hp * 0.3f && c.capital >= 0) {
        requestPath(s, i, c.capital, rd.intel);
        A.state[i] = S_FLEE; A.timer[i] = 9.0f; A.target[i] = -1;
        return;
    }

    switch (A.state[i]) {
        case S_IDLE: thinkIdle(s, i, c); break;

        case S_GATHER: {
            int t = A.target[i];
            if (t < 0 || s.map.tiles[t].resource != A.carryRes[i]) {      // tài nguyên đã cạn
                if (A.carry[i] >= 2) gotoState(s, i, S_RETURN);
                else { A.carry[i] > 0 ? gotoState(s, i, S_RETURN) : gotoState(s, i, S_IDLE); }
                A.target[i] = -1;
                break;
            }
            if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH) && distTo(s, i, t) > 1.2f) requestPath(s, i, t, rd.intel);
            break;
        }

        case S_RETURN: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive) {
                bi = nearestDropoff(s, i, c);
                A.target[i] = bi;
                if (bi < 0) { gotoState(s, i, S_IDLE); break; }
                requestPath(s, i, s.blds[bi].tile, rd.intel);
                break;
            }
            if (distTo(s, i, s.blds[bi].tile) <= 1.7f) { arriveReturn(s, i, c); break; }
            if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH)) requestPath(s, i, s.blds[bi].tile, rd.intel);
            break;
        }

        case S_BUILD: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive || s.blds[bi].done || s.blds[bi].civ != c.id) {
                gotoState(s, i, S_IDLE); break;
            }
            s.blds[bi].workers++;
            if (distTo(s, i, s.blds[bi].tile) > 1.7f && A.path[i].empty() && !(A.flags[i] & F_NEEDPATH))
                requestPath(s, i, s.blds[bi].tile, rd.intel);
            break;
        }
        case S_WORK: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive || !s.blds[bi].done || A.role[i] != ROLE_SCHOLAR) {
                gotoState(s, i, S_IDLE); break;
            }
            if (distTo(s, i, s.blds[bi].tile) > 1.7f && A.path[i].empty() && !(A.flags[i] & F_NEEDPATH))
                requestPath(s, i, s.blds[bi].tile, rd.intel);
            break;
        }

        case S_REPRODUCE: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive || !s.blds[bi].done) { gotoState(s, i, S_IDLE); break; }
            if (distTo(s, i, s.blds[bi].tile) <= 1.7f) {
                if (c.pop < c.capacity && c.food > 5) {
                    int ch = spawn(s, A.race[i], A.x[i], A.y[i], c.id, 0.0f);
                    A.home[ch] = bi;
                    s.birthsThisYear++;
                    c.food -= 4.0f + c.pop * 0.005f;
                }
                gotoState(s, i, S_IDLE);
                break;
            }
            if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH)) requestPath(s, i, s.blds[bi].tile, rd.intel);
            break;
        }
        case S_HUNT: {
            int ai = A.target[i];
            if (ai < 0 || ai >= (int)s.animals.size()) { gotoState(s, i, S_IDLE); break; }
            const Animal& a = s.animals[ai];
            if (distTo(s, i, s.tileOf(a.x, a.y)) <= 1.5f) break;
            if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH))
                requestPath(s, i, s.tileOf(a.x, a.y), rd.intel);
            break;
        }

        case S_ENTER: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size() || !s.blds[bi].alive || !s.blds[bi].done ||
                s.blds[bi].civ != c.id) { gotoState(s, i, S_IDLE); break; }
            if (distTo(s, i, s.blds[bi].tile) <= 1.7f) {
                enterBuilding(s, i, bi);
                break;
            }
            if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH))
                requestPath(s, i, s.blds[bi].tile, rd.intel);
            break;
        }

        case S_INSIDE: {
            // Tính thời gian ở bên trong và thoát được xử lý ở tick chính.
            break;
        }

        case S_FIGHT: {
            if (A.role[i] != ROLE_SOLDIER) { gotoState(s, i, S_IDLE); break; }
            int e = A.target[i];
            bool valid = e >= 0 && e < (int)A.size() && !(A.flags[e] & F_DEAD) && A.civ[e] != 0 && s.war[c.id][A.civ[e]];
            if (!valid) {
                e = findEnemy(s, i, 9.0f);
                A.target[i] = e;
            }
            if (e >= 0) break;     // act() lo việc đuổi/đánh
            if (!c.atWar || c.warTarget < 0) { gotoState(s, i, S_IDLE); break; }
            break;
        }

        case S_FLEE: {
            if (A.timer[i] <= 0) gotoState(s, i, S_IDLE);
            break;
        }
        default: gotoState(s, i, S_IDLE); break;
    }
}

}  // namespace

// ----------------------------------------------------------------------------- tick
namespace {

// Di chuyển dọc đường đi. Trả về true nếu vừa tới cuối đường.
bool moveAlong(Sim& s, int i, float dt) {
    Agents& A = s.ag;
    auto& path = A.path[i];
    if (path.empty()) return false;
    int next = path.back();
    if (tileCost(s.map.tiles[next], PM_LAND) <= 0 && next != A.goal[i]) {   // địa hình bị thay đổi (ví dụ bị bắt chìm)
        path.clear();
        A.think[i] = 0;
        return false;
    }
    const Tile& cur = s.map.tiles[tileAt(s, i)];
    float classSpeed = A.role[i] == ROLE_SOLDIER ? weapons::movementMultiplier(s, i) : 1.0f;
    float sp = RD(s, i).speed * classSpeed * tileSpeed(cur) * frontier::speedFactor(s, tileAt(s, i)) * (A.buff[i] > 0 ? 1.2f : 1.0f);
    if (cur.biome == B_DESERT && !RD(s, i).heatResist) sp *= 0.92f;
    for (const Storm& st : s.storms) {
        float dx = A.x[i] - st.x, dy = A.y[i] - st.y;
        if (dx * dx + dy * dy < st.r * st.r) { sp *= 0.6f; break; }
    }
    float step = sp * dt;
    float tx = next % s.map.w + 0.5f, ty = next / s.map.w + 0.5f;
    float dx = tx - A.x[i], dy = ty - A.y[i], d = std::sqrt(dx * dx + dy * dy);
    if (d > 1e-4f) {
        const float dirX = dx / d, dirY = dy / d;
        const float sideX = -dirY, sideY = dirX;
        float separation = 0.0f;
        s.sh.query(A.x[i], A.y[i], 0.9f, [&](int other) {
            if (other == i || (A.flags[other] & F_DEAD) || A.state[other] == S_INSIDE) return;
            const float ox = A.x[i] - A.x[other], oy = A.y[i] - A.y[other];
            const float distanceSquared = ox * ox + oy * oy;
            if (distanceSquared >= 0.9f * 0.9f) return;
            const float distance = std::sqrt(distanceSquared);
            const float side = distance > 1e-4f ?
                (ox * sideX + oy * sideY) / distance : (i < other ? -1.0f : 1.0f);
            separation += side * (0.9f - distance) / 0.9f;
        });
        const float lane = std::clamp(separation, -1.0f, 1.0f) * 0.4f;
        tx += sideX * lane;
        ty += sideY * lane;
        dx = tx - A.x[i];
        dy = ty - A.y[i];
        d = std::sqrt(dx * dx + dy * dy);
    }
    if (d <= step) {
        A.x[i] = tx; A.y[i] = ty;
        path.pop_back();
        if (path.empty()) { A.think[i] = 0; return true; }
    } else {
        A.x[i] += dx / d * step;
        A.y[i] += dy / d * step;
    }
    return false;
}

void act(Sim& s, int i, float dt) {
    Agents& A = s.ag;
    Civ* c = s.civ(A.civ[i]);
    if (!c) return;
    const RaceDef& rd = RD(s, i);
    A.cool[i] -= dt;

    switch (A.state[i]) {
        case S_GATHER: {
            int t = A.target[i];
            if (t < 0 || distTo(s, i, t) > 1.3f) break;
            Tile& tl = s.map.tiles[t];
            int res = A.carryRes[i];
            if (tl.resource != res) break;
            float mul = (res == R_WOOD) ? rd.woodMul : rd.mineMul;
            const char* researchBonus = res == R_WOOD ? "wood_gather_speed" : "mining_speed";
            mul *= clampf(1.0f + s.knowledge.modifier(c->id, researchBonus), 1.0f, 1.6f);
            if ((res == R_TITANIUM || res == R_DIAMOND)) mul *= s.cfg.govs[c->gov].mineHigh;
            if (A.buff[i] > 0) mul *= 1.5f;
            A.work[i] -= dt * mul;
            if (A.work[i] <= 0) {
                A.work[i] = baseGatherTime(res);
                A.carry[i] += 1;
                if (terrain::consumeResource(tl)) s.map.markDirty(t);
                if (A.carry[i] >= carryCap(c) || tl.resource == R_NONE) {
                    A.target[i] = -1;
                    gotoState(s, i, S_RETURN);
                }
            }
            break;
        }
        case S_BUILD: {
            int bi = A.target[i];
            if (bi < 0 || bi >= (int)s.blds.size()) break;
            Building& b = s.blds[bi];
            if (!b.alive || b.done || distTo(s, i, b.tile) > 1.7f) break;
            const float planningBonus = clampf(1.0f + s.knowledge.modifier(c->id, "build_speed"), 1.0f, 1.35f);
            b.progress += dt * rd.buildMul * planningBonus * (A.buff[i] > 0 ? 1.5f : 1.0f);
            if (b.progress >= s.cfg.blds[b.type].work) {
                buildsys::complete(s, bi);
                gotoState(s, i, S_IDLE);
            }
            break;
        }
        case S_HUNT: {
            int ai = A.target[i];
            if (ai < 0 || ai >= (int)s.animals.size()) { gotoState(s, i, S_IDLE); break; }
            Animal& a = s.animals[ai];
            if (std::sqrt((a.x - A.x[i]) * (a.x - A.x[i]) + (a.y - A.y[i]) * (a.y - A.y[i])) <= 1.5f) {
                float roll = s.rng.f();
                A.carryRes[i] = roll < 0.7f ? R_MEAT : roll < 0.9f ? R_BONES : R_MILK;
                A.carry[i] = A.carryRes[i] == R_MILK ? s.rng.rf(0.5f, 1.5f) : s.rng.rf(1.0f, 3.0f);
                if ((size_t)ai + 1 != s.animals.size()) s.animals[ai] = s.animals.back();
                s.animals.pop_back();
                s.animalVel.clear();
                A.target[i] = -1;
                gotoState(s, i, S_RETURN);
            }
            break;
        }
        case S_FIGHT: {
            int e = A.target[i];
            bool valid = e >= 0 && e < (int)A.size() && !(A.flags[e] & F_DEAD) && A.civ[e] != 0 && s.war[c->id][A.civ[e]];
            if (valid) {
                float dx = A.x[e] - A.x[i], dy = A.y[e] - A.y[i], d = std::sqrt(dx * dx + dy * dy);
                if (d < weapons::attackRange(s, i)) {
                    if (A.cool[i] <= 0) {
                        float atk = rd.attack * weapons::attackPower(s, i) * (A.buff[i] > 0 ? 1.25f : 1.0f);
                        float def = weapons::defensePower(s, e) * frontier::defenseBonus(s, s.tileOf(A.x[e], A.y[e]));
                        const float counter = weapons::classAdvantage(A.soldierClass[i], A.soldierClass[e]);
                        const float veteran = 1.0f + 0.35f * s.extra[c->id].veterancy;
                        const float before = A.hp[e];
                        A.hp[e] -= atk * counter * veteran / def * s.rng.rf(0.8f, 1.2f) * 0.6f;
                        if (before > 0 && A.hp[e] <= 0) s.extra[c->id].veterancy = std::min(1.0f, s.extra[c->id].veterancy + 0.02f);
                        A.cool[i] = 0.8f;
                    }
                } else if (d < 12.0f) {
                    stepToward(s, i, A.x[e], A.y[e], dt);
                }
            } else if (c->atWar && c->warTarget >= 0) {
                attackBuildingNear(s, i, *c, dt);
                if (A.path[i].empty() && distTo(s, i, c->warTarget) > 2.5f) marchStep(s, i, *c);
            }
            break;
        }
        case S_FLEE: A.timer[i] -= dt; break;
        default: break;
    }
}

}  // namespace

void update(Sim& s, float dt) {
    Agents& A = s.ag;
    const int n = (int)A.size();
    if (n == 0) return;
    s.paths.budget = 60000;
    const float dy = s.dtYears(dt);
    const int off = (s.tickCount * 7919) % n;

    for (int k = 0; k < n; k++) {
        int i = (k + off) % n;
        if (A.flags[i] & F_DEAD) continue;
        Civ* c = s.civ(A.civ[i]);
        if (c && !c->alive) { A.civ[i] = 0; c = nullptr; }
        const RaceDef& rd = RD(s, i);
        const int tile = tileAt(s, i);
        const Tile& tl = s.map.tiles[tile];
        // ---- ghi nhớ lãnh thổ đã ghé & thu thập tin khi trở về
{
    const uint8_t owner = tl.ownerCivId;
    const uint8_t myCiv = A.civ[i];
    if (owner != 0 && owner != myCiv) {
        A.visitedCiv[i] = owner;
    } else if (owner == myCiv && A.visitedCiv[i] != 0) {
        if (myCiv != 0 && s.civ(myCiv) && s.civ(myCiv)->alive &&
            s.civ(A.visitedCiv[i]) && s.civ(A.visitedCiv[i])->alive)
            civsys::gatherIntel(s, myCiv, A.visitedCiv[i]);
        A.visitedCiv[i] = 0;
    }
}

        

        // ---- sinh học
        A.age[i] += dy;
        if (A.buff[i] > 0) A.buff[i] -= dt;
        const float life = rd.lifespan;
        const float lifeRatio = A.age[i] / std::max(1.0f, life);
        if (lifeRatio > 0.78f) {
            const float exposure = clampf((lifeRatio - 0.78f) / 0.42f, 0.0f, 1.0f);
            const float resistance = clampf(s.knowledge.modifier(c ? c->id : 0, "old_age_resistance"), 0.0f, 0.35f);
            const float annualRisk = (0.005f + 0.18f * exposure * exposure) * (1.0f - resistance);
            if (s.rng.chance(clampf(dy * annualRisk, 0.0f, 1.0f))) { kill(s, i); continue; }
        }
        if (lifeRatio > 1.25f) { kill(s, i); continue; }
        if (A.hp[i] < rd.hp && !(c && c->starving)) A.hp[i] = std::min(rd.hp, A.hp[i] + 0.25f * dt);

        // ---- môi trường
        if (tl.height < -5) A.hp[i] -= 10.0f * dt;                                         // chết đuối
        if (tl.biome == B_VOLCANIC && !rd.heatResist && (!c || c->era < 3)) A.hp[i] -= 1.0f * dt;
        if (s.map.fire[tile]) { A.hp[i] -= 15.0f * dt; if (s.rng.chance(dt * 3.0f)) wander(s, i, A.x[i], A.y[i], 4.0f); }
        if (c && c->starving) A.hp[i] -= 0.5f * dt;
        if (A.hp[i] <= 0) { kill(s, i); continue; }

        // Người đã vào công trình biến mất khỏi bản đồ trong một khoảng thời gian ngắn.
        if (A.state[i] == S_INSIDE) {
            A.timer[i] -= dt;
            if (A.timer[i] <= 0) {
                int bi = A.target[i];
                if (bi >= 0 && bi < (int)s.blds.size() && s.blds[bi].alive) {
                    A.x[i] = s.blds[bi].tile % s.map.w + 0.5f;
                    A.y[i] = s.blds[bi].tile / s.map.w + 0.5f;
                }
                A.path[i].clear();
                A.goal[i] = -1;
                A.target[i] = -1;
                A.state[i] = S_IDLE;
                A.timer[i] = 0;
            }
            continue;
        }

        // ---- trưởng thành
        if (A.age[i] < kChildAge) {
            if (!(A.flags[i] & F_RL_CONTROLLED)) {
                A.think[i] -= dt;
                if (A.think[i] <= 0) {
                    A.think[i] = s.rng.rf(1.0f, 2.0f);
                    if (A.path[i].empty()) thinkChild(s, i, c);
                }
            }
            moveAlong(s, i, dt);
            continue;
        }

        // ---- đường đi chờ ngân sách
        if (A.flags[i] & F_NEEDPATH) {
            if (s.paths.budget > 0 && A.goal[i] >= 0) requestPath(s, i, A.goal[i], rd.intel);
            else if (A.goal[i] < 0) A.flags[i] &= ~F_NEEDPATH;
        }

        bool arrived = moveAlong(s, i, dt);
        (void)arrived;

        // ---- hành động theo trạng thái
        if (c) act(s, i, dt);

        if (A.controllerId[i] >= kMissionIdBase) continue;   // do MissionSystem điều khiển

        if (A.flags[i] & F_RL_CONTROLLED) {
            if (c && (A.state[i] == S_GATHER ||
                      A.state[i] == S_RETURN ||
                      A.state[i] == S_BUILD ||
                      A.state[i] == S_IDLE ||
                      A.state[i] == S_ENTER)) {
                A.think[i] -= dt;
                if (A.think[i] <= 0) {
                    A.think[i] = s.rng.rf(0.45f, 0.9f);
                    thinkState(s, i, *c);
                }
            }
            continue;
        }

        // ---- suy nghĩ
        A.think[i] -= dt;
        if (A.think[i] <= 0) {
            A.think[i] = s.rng.rf(0.45f, 0.9f);
            if (!c) {
                if (A.path[i].empty()) thinkHomeless(s, i);
            } else {
                if (A.state[i] == S_IDLE && !A.path[i].empty() && !(A.flags[i] & F_NEEDPATH)) discover(s, i, *c);   // đang lang thang/thám hiểm
                else thinkState(s, i, *c);
            }
        }

        // chặn mọi tình huống kẹt: đường đi cạn nhưng trạng thái chờ -> think sớm
        if (A.path[i].empty() && !(A.flags[i] & F_NEEDPATH) && A.state[i] == S_IDLE && A.think[i] > 0.9f) A.think[i] = 0.2f;
    }
}

}  // namespace agentsys
}  // namespace wb
