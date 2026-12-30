#include "systems/FrontierSystem.hpp"

#include <algorithm>
#include <cmath>

#include "systems/AgentAI.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/FireSystem.hpp"
#include "systems/Sim.hpp"
#include "systems/TerrainGen.hpp"

namespace wb {
namespace frontier {
namespace {

constexpr int kRogueCap = 60;

bool land(const Sim& s, int x, int y) { return s.map.in(x, y) && s.map.tiles[s.map.idx(x, y)].height >= 0 && tileCost(s.map.tiles[s.map.idx(x, y)], PM_LAND) > 0; }
float d2(float ax, float ay, float bx, float by) { return (ax - bx) * (ax - bx) + (ay - by) * (ay - by); }
void addFx(Sim& s, Effect::Type t, float x, float y, float r, float ttl) { Effect e; e.type = t; e.x = x; e.y = y; e.r = r; e.ttl = ttl; s.fx.push_back(e); }

void shoot(Sim& s, int kind, float x, float y, float tx, float ty, int friendCiv) {
    if (s.shots.size() > 300) return;
    Shot q;
    q.x = x; q.y = y; q.tx = tx; q.ty = ty; q.kind = (uint8_t)kind; q.friendCiv = (uint8_t)friendCiv;
    q.dur = 0.15f + std::sqrt(d2(x, y, tx, ty)) / (kind == SHOT_STORM ? 80.f : kind == SHOT_BOMB || kind == SHOT_LAVA ? 8.f : 16.f);
    s.shots.push_back(q);
}

void hurtAgents(Sim& s, float x, float y, float r, float dmg, int friendCiv, bool freeze) {
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if ((s.ag.flags[i] & F_DEAD) || d2(s.ag.x[i], s.ag.y[i], x, y) > r * r) continue;
        if (friendCiv && s.ag.civ[i] == friendCiv) continue;
        s.ag.hp[i] -= dmg;
        if (freeze) { s.ag.path[i].clear(); s.ag.goal[i] = -1; s.ag.cool[i] = 2.5f; s.ag.think[i] = 2.5f; }
    }
}

void hurtBuildings(Sim& s, float x, float y, float r, float dmg, int friendCiv) {
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        Building& b = s.blds[bi];
        if (!b.alive || (friendCiv && b.civ == friendCiv)) continue;
        if (d2(b.tile % s.map.w + 0.5f, b.tile / s.map.w + 0.5f, x, y) > r * r) continue;
        b.hp -= dmg;
        if (b.hp <= 0) buildsys::destroy(s, bi, 0);
    }
}

void hurtRogues(Sim& s, float x, float y, float r, float dmg) {
    for (Rogue& g : s.rogues) if (d2(g.x, g.y, x, y) <= r * r) g.hp -= dmg;
}

void impact(Sim& s, const Shot& q) {
    const int t = s.map.in((int)q.tx, (int)q.ty) ? s.map.idx((int)q.tx, (int)q.ty) : -1;
    switch (q.kind) {
        case SHOT_FIRE: hurtAgents(s, q.tx, q.ty, 2.2f, 7, q.friendCiv, false); hurtBuildings(s, q.tx, q.ty, 1.8f, 35, q.friendCiv);
            if (t >= 0 && s.rng.chance(0.35f)) firesys::ignite(s, t);
            addFx(s, Effect::EXPLOSION, q.tx, q.ty, 2.0f, 0.5f); break;
        case SHOT_ICE: hurtAgents(s, q.tx, q.ty, 2.0f, 5, q.friendCiv, true); if (t >= 0) s.map.fire[t] = 0; addFx(s, Effect::BLESS, q.tx, q.ty, 2.0f, 0.5f); break;
        case SHOT_STORM: hurtAgents(s, q.tx, q.ty, 2.6f, 9, q.friendCiv, false); addFx(s, Effect::LIGHTNING, q.tx, q.ty, 1.5f, 0.35f); break;
        case SHOT_BOMB: hurtAgents(s, q.tx, q.ty, 2.0f, 7, q.friendCiv, false); hurtBuildings(s, q.tx, q.ty, 1.6f, 60, q.friendCiv);
            addFx(s, Effect::EXPLOSION, q.tx, q.ty, 3.0f, 0.7f); break;
        case SHOT_ARROW: hurtRogues(s, q.tx, q.ty, 1.6f, 9); break;
        case SHOT_LAVA: hurtAgents(s, q.tx, q.ty, 2.0f, 16, 0, false); hurtBuildings(s, q.tx, q.ty, 2.0f, 70, 0);
            if (t >= 0) firesys::ignite(s, t);
            addFx(s, Effect::EXPLOSION, q.tx, q.ty, 2.2f, 0.6f); break;
    }
}

// ------------------------------------------------------------------ người không lập quốc
void walk(Sim& s, Rogue& g, float dt, float speed) {
    const float dx = g.tx - g.x, dy = g.ty - g.y, d = std::sqrt(dx * dx + dy * dy);
    if (d < 0.3f) return;
    const float step = std::min(d, speed * dt);
    const float nx = g.x + dx / d * step, ny = g.y + dy / d * step;
    if (land(s, (int)nx, (int)ny)) { g.x = nx; g.y = ny; }
    else if (land(s, (int)(g.x - dy / d * step * 3), (int)(g.y + dx / d * step * 3))) { g.x -= dy / d * step; g.y += dx / d * step; }  // men theo bờ
    else if (land(s, (int)(g.x + dy / d * step * 3), (int)(g.y - dx / d * step * 3))) { g.x += dy / d * step; g.y -= dx / d * step; }
    else { g.tx = g.homeX; g.ty = g.homeY; g.think = 1; }
}

int nearestBuilding(const Sim& s, float x, float y, float radius, int civ) {
    int best = -1; float bd = radius * radius;
    for (int i = 0; i < (int)s.blds.size(); i++) {
        const Building& b = s.blds[i];
        if (!b.alive || (civ && b.civ != civ)) continue;
        const float d = d2(b.tile % s.map.w + 0.5f, b.tile / s.map.w + 0.5f, x, y);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

void rogueThink(Sim& s, Rogue& g) {
    g.think = s.rng.rf(1.5f, 3.f);
    if (g.type == ROGUE_BANDIT) {
        if (g.loot > 0) {                                        // mang chiến lợi phẩm về sào huyệt
            g.tx = g.homeX; g.ty = g.homeY;
            if (d2(g.x, g.y, g.homeX, g.homeY) < 4) { g.loot = 0; g.hp = std::min(90.f, g.hp + 30); }
            return;
        }
        const int b = nearestBuilding(s, g.x, g.y, 80, 0);
        if (b >= 0) { g.tx = s.blds[b].tile % s.map.w + 0.5f; g.ty = s.blds[b].tile / s.map.w + 0.5f; return; }
    } else if (g.hiredFor > 0) {
        const Civ* c = s.civ(g.hiredBy);
        if (c && c->alive && c->atWar && c->warTarget >= 0) { g.tx = c->warTarget % s.map.w + 0.5f; g.ty = c->warTarget / s.map.w + 0.5f; return; }
        g.hiredFor = 0; g.hiredBy = 0;
    }
    const float r = g.type == ROGUE_BANDIT ? 30.f : 12.f;
    for (int k = 0; k < 10; k++) {
        const float x = g.homeX + s.rng.rf(-r, r), y = g.homeY + s.rng.rf(-r, r);
        if (land(s, (int)x, (int)y)) { g.tx = x; g.ty = y; return; }
    }
}

void rogueAct(Sim& s, Rogue& g) {
    if (g.cool > 0) return;
    if (g.type == ROGUE_BANDIT) {
        const int b = nearestBuilding(s, g.x, g.y, 6, 0);
        if (b < 0 || g.loot > 0) return;
        const Building& bd = s.blds[b];
        shoot(s, SHOT_BOMB, g.x, g.y, bd.tile % s.map.w + 0.5f, bd.tile / s.map.w + 0.5f, 0);
        if (Civ* c = s.civ(bd.civ)) {
            const float food = std::min(c->food * 0.15f, 12.f), gold = std::min(c->stock[R_GOLD], 5.f);
            c->food -= food; c->stock[R_GOLD] -= gold; g.loot = food + gold;
            c->stability = std::max(0.f, c->stability - 2.f);
        }
        g.cool = 12;
        return;
    }
    if (g.mana < 25) return;
    // mục tiêu: cướp trước; sau đó kẻ thù của chủ thuê, hoặc lính xâm phạm lãnh địa
    for (const Rogue& o : s.rogues)
        if (o.type == ROGUE_BANDIT && d2(o.x, o.y, g.x, g.y) < 81) {
            shoot(s, g.type == ROGUE_FIRE ? SHOT_FIRE : g.type == ROGUE_ICE ? SHOT_ICE : SHOT_STORM, g.x, g.y, o.x, o.y, g.hiredBy);
            hurtRogues(s, o.x, o.y, 1.5f, 30);
            g.mana -= 25; g.cool = 2.5f;
            return;
        }
    const float reach = g.hiredFor > 0 ? 9.f : 4.f;
    int target = -1;
    for (int i = 0; i < (int)s.ag.size(); i++) {
        if (s.ag.role[i] != ROLE_SOLDIER || d2(s.ag.x[i], s.ag.y[i], g.x, g.y) > reach * reach) continue;
        if (g.hiredFor > 0 && !s.war[g.hiredBy][s.ag.civ[i]]) continue;
        target = i; break;
    }
    float tx = 0, ty = 0;
    if (target >= 0) { tx = s.ag.x[target]; ty = s.ag.y[target]; }
    else if (g.hiredFor > 0) {
        const Civ* c = s.civ(g.hiredBy);
        const int b = c && c->warTarget >= 0 ? nearestBuilding(s, g.x, g.y, 10, 0) : -1;
        if (b < 0 || !s.war[g.hiredBy][s.blds[b].civ]) return;
        tx = s.blds[b].tile % s.map.w + 0.5f; ty = s.blds[b].tile / s.map.w + 0.5f;
    } else return;
    const int kind = g.type == ROGUE_FIRE ? SHOT_FIRE : g.type == ROGUE_ICE ? SHOT_ICE : SHOT_STORM;
    shoot(s, kind, g.x, g.y, tx, ty, g.hiredBy);
    if (g.type == ROGUE_STORM) for (int k = 0; k < 2; k++) shoot(s, kind, tx, ty, tx + s.rng.rf(-3, 3), ty + s.rng.rf(-3, 3), g.hiredBy);
    g.mana -= 25; g.cool = 2.5f;
}

void rogues(Sim& s, float dt) {
    for (Rogue& g : s.rogues) {
        g.cool -= dt; g.think -= dt;
        g.mana = std::min(100.f, g.mana + dt * (s.feat[s.map.idx((int)g.x, (int)g.y)] == FEAT_SACRED ? 9.f : 4.f));
        if (g.hiredFor > 0) g.hiredFor -= dt;
        if (g.think <= 0) rogueThink(s, g);
        walk(s, g, dt * speedFactor(s, s.map.idx((int)g.x, (int)g.y)), g.type == ROGUE_BANDIT ? 2.6f : 1.6f);
        rogueAct(s, g);
    }
}

void defendAgainstRogues(Sim& s) {   // lính và tháp canh phản công
    for (Rogue& g : s.rogues) {
        for (int i = 0; i < (int)s.ag.size(); i++)
            if (s.ag.role[i] == ROLE_SOLDIER && s.ag.civ[i] != g.hiredBy && d2(s.ag.x[i], s.ag.y[i], g.x, g.y) < 16) {
                g.hp -= 4;
                if (g.type == ROGUE_BANDIT) s.ag.hp[i] -= 2;
            }
        const int b = nearestBuilding(s, g.x, g.y, 9, 0);
        if (b >= 0 && g.type == ROGUE_BANDIT && s.blds[b].done &&
            (s.blds[b].type == BLD_WATCHTOWER || s.blds[b].type == BLD_CASTLE || s.blds[b].type == BLD_GARRISON || s.blds[b].type == BLD_TOWNHALL))
            shoot(s, SHOT_ARROW, s.blds[b].tile % s.map.w + 0.5f, s.blds[b].tile / s.map.w + 0.5f, g.x, g.y, s.blds[b].civ);
    }
    for (size_t k = 0; k < s.rogues.size();) {
        if (s.rogues[k].hp > 0) { k++; continue; }
        const Rogue g = s.rogues[k];
        if (g.type != ROGUE_BANDIT) s.log(2, "%s đã gục ngã tại (%d, %d)", rogueName(g.type), (int)g.x, (int)g.y);
        if (Civ* c = s.civ(s.map.tiles[s.map.idx((int)g.x, (int)g.y)].ownerCivId)) { c->food += g.loot; c->stock[R_GOLD] += g.type == ROGUE_BANDIT ? 3 : 25; }
        s.rogues.erase(s.rogues.begin() + k);
    }
}

void recruitRogues(Sim& s) {          // cướp nổi lên nơi đói kém/bất ổn; phù thủy xuất hiện ở rừng thiêng
    int count[ROGUE_COUNT] = {0};
    for (const Rogue& g : s.rogues) count[g.type]++;
    bool unrest = false;
    for (const Civ& c : s.civs) if (c.alive && (c.starving || c.stability < 45)) unrest = true;
    if (s.year() >= 8 && count[ROGUE_BANDIT] < (unrest ? 5 : 2) && s.rng.chance(unrest ? 0.2f : 0.08f) && !s.lairs.empty()) {
        const int t = s.lairs[s.rng.range(0, (int)s.lairs.size())];
        spawnRogue(s, ROGUE_BANDIT, t % s.map.w + 0.5f, t / s.map.w + 0.5f);
    }
    const int kind = s.rng.range(ROGUE_FIRE, ROGUE_COUNT);
    if (s.year() >= 15 && count[kind] < 2 && s.rng.chance(0.08f) && !s.towers.empty()) {
        const int t = s.towers[s.rng.range(0, (int)s.towers.size())];
        if (spawnRogue(s, kind, t % s.map.w + 0.5f, t / s.map.w + 0.5f)) s.log(2, "%s xuất hiện tại (%d, %d)", rogueName(kind), t % s.map.w, t / s.map.w);
    }
    for (Rogue& g : s.rogues) {       // nước đang chiến tranh thuê phù thủy
        if (g.type == ROGUE_BANDIT || g.hiredFor > 0 || !s.rng.chance(0.03f)) continue;
        for (Civ& c : s.civs)
            if (c.alive && c.atWar && c.stock[R_GOLD] >= 20) {
                c.stock[R_GOLD] -= 20; g.hiredBy = c.id; g.hiredFor = 60; g.think = 0;
                s.log(2, "%s thuê %s tham chiến", s.civName(c.id).c_str(), rogueName(g.type));
                break;
            }
    }
}

// ------------------------------------------------------------------ thiên tai
void zones(Sim& s, float dt) {
    for (size_t k = 0; k < s.zones.size();) {
        Zone& z = s.zones[k];
        z.ttl -= dt; z.age += dt;
        auto randomTile = [&]() {
            const float a = s.rng.f() * 6.2831853f, r = z.r * std::sqrt(s.rng.f());
            const int x = (int)(z.x + std::cos(a) * r), y = (int)(z.y + std::sin(a) * r);
            return s.map.in(x, y) ? s.map.idx(x, y) : -1;
        };
        const int samples = (int)(z.r * z.r * dt) + 1;
        if (z.type == DIS_RAIN) {
            for (int n = 0; n < samples * 4; n++) {
                const int t = randomTile();
                if (t < 0) continue;
                s.map.fire[t] = 0;
                Tile& tl = s.map.tiles[t];
                if (tl.height > 0 && tl.biome != B_DESERT && tl.resource == R_NONE && s.map.bldAt[t] < 0 && s.feat[t] == FEAT_NONE && s.rng.chance(0.004f)) { terrain::placeResource(tl, R_WOOD); s.map.markDirty(t); }
            }
        } else if (z.type == DIS_DROUGHT) {
            for (int n = 0; n < samples; n++) if (s.rng.chance(0.002f)) { const int t = randomTile(); if (t >= 0) firesys::ignite(s, t); }
        } else if (z.type == DIS_FLOOD) {
            for (int i = 0; i < (int)s.ag.size(); i++)
                if (d2(s.ag.x[i], s.ag.y[i], z.x, z.y) < z.r * z.r && s.map.tiles[s.tileOf(s.ag.x[i], s.ag.y[i])].height < 25) s.ag.hp[i] -= 0.8f * dt;
            for (int n = 0; n < samples * 4; n++) { const int t = randomTile(); if (t >= 0) s.map.fire[t] = 0; }
            for (Building& b : s.blds)
                if (b.alive && (b.type == BLD_FARM || b.type == BLD_HOUSE) && d2(b.tile % s.map.w, b.tile / s.map.w, z.x, z.y) < z.r * z.r && s.map.tiles[b.tile].height < 25) b.hp -= 4 * dt;
        } else if (z.type == DIS_VOLCANO) {
            if (s.rng.chance(dt * 2.5f)) shoot(s, SHOT_LAVA, z.x, z.y, z.x + s.rng.rf(-z.r, z.r), z.y + s.rng.rf(-z.r, z.r), 0);
        } else if (z.type == DIS_TSUNAMI) {
            const float ring = z.age * 7.f;   // vòng sóng lan ra
            for (int i = 0; i < (int)s.ag.size(); i++) {
                const float d = std::sqrt(d2(s.ag.x[i], s.ag.y[i], z.x, z.y));
                if (std::fabs(d - ring) < 2.f && s.map.tiles[s.tileOf(s.ag.x[i], s.ag.y[i])].height < 18) s.ag.hp[i] -= 14 * dt;
            }
            for (Building& b : s.blds) {
                const float d = std::sqrt(d2(b.tile % s.map.w, b.tile / s.map.w, z.x, z.y));
                if (b.alive && std::fabs(d - ring) < 2.f && s.map.tiles[b.tile].height < 18) b.hp -= 120 * dt;
            }
            if (ring > z.r * 2) z.ttl = 0;
        } else if (z.type == DIS_PLAGUE) {
            for (int i = 0; i < (int)s.ag.size(); i++)
                if (d2(s.ag.x[i], s.ag.y[i], z.x, z.y) < z.r * z.r && s.rng.chance(0.012f * dt)) agentsys::kill(s, i);
        }
        if (z.ttl <= 0) s.zones.erase(s.zones.begin() + k); else k++;
    }
}

// ------------------------------------------------------------------ kinh tế
float supply(const Civ& c, int good) { return good == GOOD_FOOD ? c.food : c.stock[good == GOOD_WOOD ? R_WOOD : good == GOOD_STONE ? R_STONE : R_IRON]; }
float demand(const Civ& c, int good) {
    static const float base[GOOD_COUNT] = {40, 40, 25, 12}, perHead[GOOD_COUNT] = {0.8f, 0.3f, 0.2f, 0.1f};
    return base[good] + perHead[good] * c.pop;
}

// bọn cướp chặn đánh đoàn buôn đường bộ
void ambush(Sim& s) {
    for (Rogue& g : s.rogues) {
        if (g.type != ROGUE_BANDIT || g.loot > 0) continue;
        for (size_t k = 0; k < s.caravans.size(); k++) {
            const Caravan& c = s.caravans[k];
            if (c.sea || d2(g.x, g.y, c.x, c.y) > 9) continue;
            g.loot = c.amount + c.backAmount;
            s.log(1, "Đoàn buôn của %s bị cướp", s.civName(c.from).c_str());
            s.caravans.erase(s.caravans.begin() + k);
            break;
        }
    }
}

void samplePrices(Sim& s) {
    PriceSample ps;
    for (int g = 0; g < GOOD_COUNT; g++) {
        float sum = 0; int n = 0;
        for (const Civ& c : s.civs) if (c.alive) { sum += price(s, c.id, g); n++; }
        ps.p[g] = n ? sum / n : 1.f;
    }
    s.priceHistory.push_back(ps);
    if (s.priceHistory.size() > 200) s.priceHistory.erase(s.priceHistory.begin());
}

// ------------------------------------------------------------------ nhịp giây / năm
void everySecond(Sim& s) {
    defendAgainstRogues(s);
    ambush(s);
    const int se = season(s);
    for (Civ& c : s.civs) {
        if (!c.alive || c.capital < 0) continue;
        int rivers = 0;
        if ((int)s.cache.size() >= c.id)
            for (int bi : s.cache[c.id - 1].houses) if (bi >= 0 && bi < (int)s.blds.size() && s.feat[s.blds[bi].tile] == FEAT_RIVER) rivers++;
        float delta = rivers * 0.1f;                                 // ven sông được thêm cá
        if (se == 2) delta += c.pop * 0.003f;                        // thu hoạch
        if (se == 3) delta -= c.pop * 0.0015f;                        // đông tốn lương thực
        for (const Zone& z : s.zones) {
            if (d2(c.capital % s.map.w, c.capital / s.map.w, z.x, z.y) > z.r * z.r) continue;
            if (z.type == DIS_DROUGHT) delta -= c.pop * 0.02f + 0.5f;
            if (z.type == DIS_RAIN) delta += c.pop * 0.008f + 0.2f;
        }
        c.food = std::max(0.f, c.food + delta);
    }
    for (int t : s.ruins) {   // phế tích: chủ đất đầu tiên học được tri thức cổ
        if (s.feat[t] != FEAT_RUIN) continue;
        if (Civ* c = s.civ(s.map.tiles[t].ownerCivId)) {
            c->research += 40; c->stock[R_GOLD] += 15; s.feat[t] = FEAT_RUIN_USED;
            s.log(2, "%s giải mã một phế tích cổ", s.civName(c->id).c_str());
        }
    }
}

void everyYear(Sim& s) {
    recruitRogues(s);
    samplePrices(s);
    // dân sống gần đầm lầy dễ mắc bệnh; rừng thiêng giúp lòng người yên
    for (int i = 0; i < (int)s.ag.size(); i++) if (s.feat[s.tileOf(s.ag.x[i], s.ag.y[i])] == FEAT_SWAMP && s.rng.chance(0.004f)) s.ag.hp[i] *= 0.6f;
    for (int t = 0; t < s.map.count(); t += 7) {
        if (s.feat[t] == FEAT_SACRED) { if (Civ* c = s.civ(s.map.tiles[t].ownerCivId)) c->stability = std::min(100.f, c->stability + 0.15f); }
        else if (s.feat[t] == FEAT_RIVER && s.map.tiles[t].ownerCivId && s.rng.chance(0.004f)) { s.feat[t] = FEAT_BRIDGE; s.map.markDirty(t); }
    }
    if (s.disasters && s.year() > 20 && s.rng.chance(0.06f)) {
        const int type = s.rng.range(0, DIS_COUNT);
        for (int k = 0; k < 100; k++) {
            const int x = s.rng.range(10, s.map.w - 10), y = s.rng.range(10, s.map.h - 10);
            if (!land(s, x, y)) continue;
            cast(s, type, (float)x, (float)y, type == DIS_VOLCANO ? 7.f : s.rng.rf(8, 16));
            break;
        }
    }
}

}  // namespace

// ------------------------------------------------------------------ công khai
const char* disasterName(int t) { static const char* n[] = {"Mưa", "Hạn hán", "Động đất", "Lũ lụt", "Núi lửa", "Sóng thần", "Dịch bệnh"}; return t >= 0 && t < DIS_COUNT ? n[t] : "?"; }
const char* rogueName(int t) { static const char* n[] = {"Cướp", "Phù thủy Lửa", "Phù thủy Băng", "Phù thủy Sấm"}; return t >= 0 && t < ROGUE_COUNT ? n[t] : "?"; }
const char* goodName(int g) { static const char* n[] = {"Lương thực", "Gỗ", "Đá", "Sắt"}; return g >= 0 && g < GOOD_COUNT ? n[g] : "?"; }
const char* seasonName(int v) { static const char* n[] = {"Xuân", "Hạ", "Thu", "Đông"}; return n[v & 3]; }
const char* featureName(int f) { static const char* n[] = {"", "Sông", "Cầu", "Đầm lầy", "Đồi", "Rừng thiêng", "Đất nhiễm phép", "Phế tích", "Phế tích đã khám phá", "Hang động"}; return f >= 0 && f <= FEAT_CAVE ? n[f] : ""; }
int season(const Sim& s) { return s.year() % 4; }

float speedFactor(const Sim& s, int t) {
    if (t < 0 || t >= (int)s.feat.size()) return 1.f;
    switch (s.feat[t]) {
        case FEAT_RIVER: return season(s) == 3 ? 1.f : 0.8f;   // đông: sông đóng băng
        case FEAT_SWAMP: return 0.75f;
        case FEAT_HILL: return 0.92f;
        default: return 1.f;
    }
}
float defenseBonus(const Sim& s, int t) {
    if (t < 0 || t >= (int)s.feat.size()) return 1.f;
    return s.feat[t] == FEAT_HILL ? 1.3f : s.feat[t] == FEAT_RIVER ? 0.85f : 1.f;
}
float price(const Sim& s, int civId, int good) {
    if (civId <= 0 || civId > (int)s.civs.size()) return 1.f;
    const Civ& c = s.civs[civId - 1];
    return clampf(demand(c, good) / (supply(c, good) + 8.f), 0.25f, 4.f);
}

int plantForest(Sim& s, float cx, float cy, int radius, float density) {
    int n = 0;
    for (int y = (int)cy - radius; y <= (int)cy + radius; y++)
        for (int x = (int)cx - radius; x <= (int)cx + radius; x++) {
            if (!s.map.in(x, y) || d2(x, y, cx, cy) > radius * radius + 1) continue;
            const int t = s.map.idx(x, y);
            Tile& tl = s.map.tiles[t];
            if (tl.height <= 0 || tl.height > 70 || tl.resource != R_NONE || s.map.bldAt[t] >= 0 || s.map.fire[t] || !s.rng.chance(density)) continue;
            terrain::placeResource(tl, R_WOOD);
            s.map.markDirty(t);
            n++;
        }
    return n;
}

bool spawnRogue(Sim& s, int type, float x, float y) {
    if (type < 0 || type >= ROGUE_COUNT || (int)s.rogues.size() >= kRogueCap || !land(s, (int)x, (int)y)) return false;
    Rogue g;
    g.type = (uint8_t)type; g.x = g.homeX = g.tx = x; g.y = g.homeY = g.ty = y;
    g.hp = type == ROGUE_BANDIT ? 90.f : 180.f;
    s.rogues.push_back(g);
    return true;
}

void cast(Sim& s, int type, float x, float y, float r) {
    if (type < 0 || type >= DIS_COUNT || !s.inMap(x, y) || s.zones.size() > 12) return;
    Zone z;
    z.type = (uint8_t)type; z.x = x; z.y = y; z.r = std::max(3.f, r);
    static const float ttl[DIS_COUNT] = {20, 30, 3, 18, 22, 20, 25};
    z.ttl = ttl[type];
    if (type == DIS_RAIN || type == DIS_DROUGHT)   // mưa và hạn triệt tiêu nhau
        s.zones.erase(std::remove_if(s.zones.begin(), s.zones.end(), [&](const Zone& o) {
            return o.type == (type == DIS_RAIN ? DIS_DROUGHT : DIS_RAIN) && d2(o.x, o.y, x, y) < (o.r + r) * (o.r + r); }), s.zones.end());
    if (type == DIS_QUAKE) {
        hurtBuildings(s, x, y, z.r, s.rng.rf(80, 220), 0);
        for (int i = 0; i < (int)s.ag.size(); i++) if (d2(s.ag.x[i], s.ag.y[i], x, y) < z.r * z.r && s.rng.chance(0.08f)) agentsys::kill(s, i);
    }
    if (type == DIS_VOLCANO) {
        const int rr = (int)(z.r * 0.6f) + 1;
        for (int dy = -rr; dy <= rr; dy++)
            for (int dx = -rr; dx <= rr; dx++) {
                const int tx = (int)x + dx, ty = (int)y + dy;
                if (!s.map.in(tx, ty) || dx * dx + dy * dy > rr * rr) continue;
                const int t = s.map.idx(tx, ty);
                Tile& tl = s.map.tiles[t];
                const bool peak = dx * dx + dy * dy <= 4;
                tl.biome = peak ? B_MOUNTAIN : B_VOLCANIC;
                tl.height = static_cast<decltype(tl.height)>(peak ? 80 : std::max<int>(3, tl.height));
                tl.resource = R_NONE;
                s.feat[t] = FEAT_NONE;
                s.map.markDirty(t);
            }
        hurtBuildings(s, x, y, (float)rr, 9999, 0);
        hurtAgents(s, x, y, (float)rr, 60, 0, false);
    }
    s.zones.push_back(z);
    s.log(3, "Thiên tai: %s tại (%d, %d)", disasterName(type), (int)x, (int)y);
}

void generate(Sim& s) {
    const int w = s.map.w, h = s.map.h, n = s.map.count();
    s.feat.assign(n, FEAT_NONE);
    s.ruins.clear(); s.lairs.clear(); s.towers.clear();
    Rng r(s.seed * 2654435761ull + 17);
    auto pick = [&](auto ok) {
        for (int k = 0; k < 4000; k++) {
            const int x = r.range(6, w - 6), y = r.range(6, h - 6), t = s.map.idx(x, y);
            if (s.map.tiles[t].height >= 2 && ok(s.map.tiles[t])) return t;
        }
        return -1;
    };
    auto blob = [&](int t, int radius, uint8_t f, bool forest) {
        if (t < 0) return;
        const int cx = t % w, cy = t / w;
        for (int dy = -radius; dy <= radius; dy++)
            for (int dx = -radius; dx <= radius; dx++) {
                if (!s.map.in(cx + dx, cy + dy) || dx * dx + dy * dy > radius * radius || !r.chance(0.8f)) continue;
                const int u = s.map.idx(cx + dx, cy + dy);
                Tile& tl = s.map.tiles[u];
                if (tl.height < 1 || tl.height > 68 || s.feat[u] != FEAT_NONE || s.map.bldAt[u] >= 0) continue;
                s.feat[u] = f;
                if (forest && tl.resource == R_NONE && r.chance(0.55f)) terrain::placeResource(tl, R_WOOD);
            }
    };
    for (int k = 0; k < w / 20; k++) {                              // sông chảy từ cao xuống biển
        int t = pick([](const Tile& tl) { return tl.height > 55; });
        std::vector<uint8_t> seen(n, 0);
        for (int len = 0; t >= 0 && len < w * 2; len++) {
            seen[t] = 1;
            if (s.map.tiles[t].height < 0) break;
            if (s.map.tiles[t].height <= 70) s.feat[t] = FEAT_RIVER;
            const int x = t % w, y = t / w;
            int best = -1; float bh = 1e9f;
            const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
            for (int d = 0; d < 4; d++) {
                if (!s.map.in(x + ox[d], y + oy[d])) continue;
                const int u = s.map.idx(x + ox[d], y + oy[d]);
                const float v = s.map.tiles[u].height + r.f() * 5.f;
                if (!seen[u] && v < bh) { bh = v; best = u; }
            }
            t = best;
        }
    }
    for (int k = 0; k < w / 16; k++) blob(pick([](const Tile& tl) { return tl.height <= 10 && (tl.biome == B_PLAINS || tl.biome == B_JUNGLE); }), 4, FEAT_SWAMP, false);
    for (int k = 0; k < w / 10; k++) blob(pick([](const Tile& tl) { return tl.height >= 40 && tl.height <= 66 && tl.biome != B_MOUNTAIN; }), 3, FEAT_HILL, false);
    for (int k = 0; k < 5; k++) {
        const int t = pick([](const Tile& tl) { return tl.biome == B_JUNGLE || tl.biome == B_PLAINS; });
        blob(t, 5, FEAT_SACRED, true);
        if (t >= 0) s.towers.push_back(t);
    }
    for (int k = 0; k < 4; k++) {
        const int t = pick([](const Tile& tl) { return tl.biome == B_VOLCANIC || tl.biome == B_DESERT || tl.biome == B_TUNDRA; });
        blob(t, 5, FEAT_CORRUPT, false);
        if (t >= 0) s.towers.push_back(t);
    }
    for (int k = 0; k < 10; k++) { const int t = pick([](const Tile& tl) { return tl.resource == R_NONE && tl.biome != B_MOUNTAIN; }); if (t >= 0) { s.feat[t] = FEAT_RUIN; s.ruins.push_back(t); } }
    for (int k = 0; k < 12; k++) { const int t = pick([](const Tile& tl) { return tl.resource == R_NONE && tl.height >= 45 && tl.height <= 68; }); if (t >= 0) { s.feat[t] = FEAT_CAVE; s.lairs.push_back(t); } }
    if (s.lairs.empty()) s.lairs = s.towers;
    s.map.dirtyAll = true;
}

void update(Sim& s, float dt) {
    if ((int)s.feat.size() != s.map.count()) generate(s);
    rogues(s, dt);
    zones(s, dt);
    for (size_t k = 0; k < s.shots.size();) {
        s.shots[k].t += dt;
        if (s.shots[k].t >= s.shots[k].dur) { const Shot q = s.shots[k]; s.shots.erase(s.shots.begin() + k); impact(s, q); }
        else k++;
    }
    s.tFrontier += dt;
    if (s.tFrontier >= 1.f) { s.tFrontier -= 1.f; everySecond(s); }
    while (s.frontierYear < s.year()) { s.frontierYear++; everyYear(s); }
}

}  // namespace frontier
}  // namespace wb
