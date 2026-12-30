#include "systems/FireSystem.hpp"

#include "systems/AgentAI.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/TerrainGen.hpp"

namespace wb {
namespace firesys {

static bool flammable(const Sim& s, int i, Rng& rng) {
    const Tile& t = s.map.tiles[i];
    if (t.height < 0 || s.map.fire[i]) return false;
    if (t.resource == R_WOOD) return true;
    if (s.map.bldAt[i] >= 0) return rng.chance(0.6f);
    if (t.biome == B_JUNGLE) return rng.chance(0.3f);
    if (t.biome == B_PLAINS) return rng.chance(0.05f);
    return false;
}

void ignite(Sim& s, int i) {
    if (i < 0 || i >= s.map.count()) return;
    const Tile& t = s.map.tiles[i];
    if (t.height < 0 || s.map.fire[i]) return;
    s.map.fire[i] = (uint8_t)s.rng.range(60, 110);     // 6-11 giây
    s.map.fireList.push_back(i);
}

void meteorImpact(Sim& s, float x, float y) {
    WorldMap& m = s.map;
    const float R = 4.5f;
    int cx = (int)x, cy = (int)y;
    for (int ty = cy - 7; ty <= cy + 7; ty++)
        for (int tx = cx - 7; tx <= cx + 7; tx++) {
            if (!m.in(tx, ty)) continue;
            float d = std::sqrt((float)((tx - cx) * (tx - cx) + (ty - cy) * (ty - cy)));
            int i = m.idx(tx, ty);
            Tile& t = m.tiles[i];
            if (d <= R * 0.5f) {                       // hố sâu độ cao -10
                t.height = -10;
                terrain::refreshTile(s, i);
            } else if (d <= R) {                       // vành đá lửa + rải Titanium / Kim cương
                if (t.height >= 0) {
                    t.biome = B_VOLCANIC;
                    if (m.bldAt[i] >= 0) buildsys::destroy(s, m.bldAt[i], 0);
                    float r = s.rng.f();
                    t.resource = R_NONE;
                    if (r < 0.14f) terrain::placeResource(t, R_TITANIUM);
                    else if (r < 0.28f) terrain::placeResource(t, R_DIAMOND);
                    else if (r < 0.38f) terrain::placeResource(t, R_STONE);
                    m.markDirty(i);
                }
            } else if (d <= R + 2.5f && t.resource == R_WOOD && s.rng.chance(0.6f)) {
                ignite(s, i);
            }
        }
    for (int i = 0; i < (int)s.ag.size(); i++) {
        float dx = s.ag.x[i] - x, dy = s.ag.y[i] - y;
        if (dx * dx + dy * dy < (R + 0.5f) * (R + 0.5f)) s.ag.hp[i] = -1;
    }
    for (int bi = 0; bi < (int)s.blds.size(); bi++) {
        Building& b = s.blds[bi];
        if (!b.alive) continue;
        float dx = (b.tile % m.w) - x, dy = (b.tile / m.w) - y;
        if (dx * dx + dy * dy < R * R) buildsys::destroy(s, bi, 0);
    }
    s.fx.push_back({Effect::EXPLOSION, x, y, 0, 1.2f, R});
    m.ownerDirty = true;
    s.log(4, "Thiên thạch rơi xuống (%d, %d), để lại hố sâu", cx, cy);
}

void update(Sim& s, float dt) {
    WorldMap& m = s.map;
    // ---- lửa
    for (int k = (int)m.fireList.size() - 1; k >= 0; k--) {
        int i = m.fireList[k];
        int left = (int)m.fire[i] - ((s.tickCount & 1) ? 0 : 1);   // 1 đơn vị = 0.1s (tick = 0.05s)
        int bi = m.bldAt[i];
        if (bi >= 0 && s.blds[bi].alive) {
            s.blds[bi].hp -= 12.0f * dt;
            if (s.blds[bi].hp <= 0) buildsys::destroy(s, bi, 0);
        }
        if (s.rng.chance(dt * 1.2f)) {      // lan sang ô kề
            const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
            int d = s.rng.range(0, 4);
            int nx = i % m.w + ox[d], ny = i / m.w + oy[d];
            if (m.in(nx, ny) && flammable(s, m.idx(nx, ny), s.rng)) ignite(s, m.idx(nx, ny));
        }
        if (left <= 0) {
            m.fire[i] = 0;
            Tile& t = m.tiles[i];
            if (t.resource == R_WOOD) { t.resource = R_NONE; t.resourceHp = 0; }
            m.markDirty(i);
            m.fireList[k] = m.fireList.back();
            m.fireList.pop_back();
        } else m.fire[i] = (uint8_t)left;
    }

    // ---- thiên nhiên: cây mọc lại
    s.tNature += dt;
    if (s.tNature >= 0.5f) {
        s.tNature = 0;
        int samples = std::max(4, m.count() / 700);
        for (int k = 0; k < samples; k++) {
            int i = s.rng.range(0, m.count());
            Tile& t = m.tiles[i];
            if (t.height < 0 || t.height > 60 || t.resource != R_NONE || m.bldAt[i] >= 0 || m.fire[i]) continue;
            float base = 0;
            switch (t.biome) {
                case B_JUNGLE: base = 0.07f; break;
                case B_PLAINS: base = 0.014f; break;
                case B_TUNDRA: base = 0.005f; break;
                default: continue;
            }
            int x = i % m.w, y = i / m.w, trees = 0;
            const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
            for (int d = 0; d < 4; d++)
                if (m.in(x + ox[d], y + oy[d]) && m.tiles[m.idx(x + ox[d], y + oy[d])].resource == R_WOOD) trees++;
            if (s.rng.chance(base * (trees + (t.biome == B_JUNGLE ? 0.3f : 0.f)))) {
                terrain::placeResource(t, R_WOOD);
                m.markDirty(i);
            }
        }
    }

    // ---- bão tuyết (di chuyển, làm chậm, biến đất thành băng)
    for (int k = (int)s.storms.size() - 1; k >= 0; k--) {
        Storm& st = s.storms[k];
        st.ttl -= dt;
        st.x += st.vx * dt; st.y += st.vy * dt;
        if (st.x < 0 || st.x > m.w) st.vx = -st.vx;
        if (st.y < 0 || st.y > m.h) st.vy = -st.vy;
        if (s.rng.chance(dt * 0.8f)) { st.vx = s.rng.rf(-2.f, 2.f); st.vy = s.rng.rf(-2.f, 2.f); }
        for (int q = 0; q < 6; q++) {
            float ang = s.rng.f() * 6.2831853f, r = st.r * std::sqrt(s.rng.f());
            int x = (int)(st.x + std::cos(ang) * r), y = (int)(st.y + std::sin(ang) * r);
            if (!m.in(x, y)) continue;
            int i = m.idx(x, y);
            Tile& t = m.tiles[i];
            if (m.fire[i]) m.fire[i] = 1;
            if (t.biome == B_PLAINS && t.resource == R_NONE && m.bldAt[i] < 0 && s.rng.chance(0.08f)) { t.biome = B_TUNDRA; m.markDirty(i); }
        }
        for (int i = 0; i < (int)s.ag.size(); i++) {
            float dx = s.ag.x[i] - st.x, dy = s.ag.y[i] - st.y;
            if (dx * dx + dy * dy < st.r * st.r && s.ag.race[i] != RACE_DWARF) s.ag.hp[i] -= 0.6f * dt;
        }
        if (st.ttl <= 0) { s.storms[k] = s.storms.back(); s.storms.pop_back(); }
    }

    // ---- thiên thạch đã lên lịch
    for (int k = (int)s.meteors.size() - 1; k >= 0; k--) {
        s.meteors[k].t -= dt;
        if (s.meteors[k].t <= 0) {
            Meteor mt = s.meteors[k];
            s.meteors[k] = s.meteors.back(); s.meteors.pop_back();
            meteorImpact(s, mt.x, mt.y);
        }
    }

    // ---- hiệu ứng
    for (int k = (int)s.fx.size() - 1; k >= 0; k--) {
        s.fx[k].t += dt;
        if (s.fx[k].t >= s.fx[k].ttl) { s.fx[k] = s.fx.back(); s.fx.pop_back(); }
    }
}

}  // namespace firesys
}  // namespace wb
