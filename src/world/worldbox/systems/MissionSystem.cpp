#include "systems/MissionSystem.hpp"

#include <algorithm>
#include <cmath>

#include "systems/AgentAI.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/CivSystem.hpp"
#include "systems/Sim.hpp"
#include "systems/TerrainGen.hpp"

namespace wb {
namespace mission {
namespace {

bool walkable(const Sim& s, int t) { return tileCost(s.map.tiles[t], PM_LAND) > 0 && s.map.tiles[t].height >= 0; }

int nearestLand(const Sim& s, int x, int y) {
    for (int r = 0; r < 60; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (std::max(std::abs(dx), std::abs(dy)) != r || !s.map.in(x + dx, y + dy)) continue;
                const int t = s.map.idx(x + dx, y + dy);
                if (walkable(s, t)) return t;
            }
    return -1;
}

float dist(const Sim& s, int i, int t) {
    const float dx = t % s.map.w + 0.5f - s.ag.x[i], dy = t / s.map.w + 0.5f - s.ag.y[i];
    return std::sqrt(dx * dx + dy * dy);
}

void go(Sim& s, int i, int t) {
    Agents& A = s.ag;
    if (A.goal[i] == t && !A.path[i].empty()) return;
    A.goal[i] = t;
    A.path[i].clear();
    s.paths.budget = 40000;
    const int here = s.tileOf(A.x[i], A.y[i]);
    s.paths.astar(s.map, here, t, PM_LAND, 1.15f, 30000, A.path[i]);
    if (A.path[i].empty() && here != t) {   // không có đường bộ: đi thẳng từng bước để khỏi đứng yên
        const int hx = here % s.map.w, hy = here / s.map.w, tx = t % s.map.w, ty = t / s.map.w;
        const int nx = hx + (tx > hx) - (tx < hx), ny = hy + (ty > hy) - (ty < hy);
        if (s.map.in(nx, ny) && walkable(s, s.map.idx(nx, ny))) A.path[i].assign(1, s.map.idx(nx, ny));
    }
}

int findResource(const Sim& s, int i) {
    const int cx = (int)s.ag.x[i], cy = (int)s.ag.y[i];
    int best = -1, bd = 1 << 30;
    for (int y = cy - 45; y <= cy + 45; y++)
        for (int x = cx - 45; x <= cx + 45; x++) {
            if (!s.map.in(x, y)) continue;
            const int t = s.map.idx(x, y);
            if (s.map.tiles[t].resource == R_NONE || !walkable(s, t) || s.map.fire[t]) continue;
            const int d = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d < bd) { bd = d; best = t; }
        }
    return best;
}

int randomLand(Sim& s, int i, float radius) {
    for (int k = 0; k < 40; k++) {
        const int x = (int)(s.ag.x[i] + s.rng.rf(-radius, radius)), y = (int)(s.ag.y[i] + s.rng.rf(-radius, radius));
        if (s.map.in(x, y) && walkable(s, s.map.idx(x, y))) return s.map.idx(x, y);
    }
    return -1;
}

void finish(Sim& s, Mission& m, bool ok, const std::string& who, const char* text) {
    m.done = 1; m.failed = !ok; if (ok) m.progress = 1;
    s.log(ok ? 2 : 1, "Agent %s: %s", who.c_str(), text);
}

void step(Sim& s, Mission& m, int i, float dt) {
    Agents& A = s.ag;
    const std::string who = A.customName[i];
    A.age[i] = 25.f;                                   // anh hùng không già đi
    A.state[i] = S_IDLE;
    const float maxHp = s.cfg.races[A.race[i]].hp * 3.f;
    A.hp[i] = std::min(maxHp, A.hp[i] + 2.f * dt);

    Civ* tc = s.civ(m.targetCiv);
    if (needsCiv(m.type) && !m.done) {
        if (!tc || !tc->alive || tc->capital < 0) {
            finish(s, m, m.type == MIS_DESTROY, who, m.type == MIS_DESTROY ? "vương quốc mục tiêu đã sụp đổ" : "vương quốc mục tiêu không còn");
            return;
        }
        m.targetTile = tc->capital;
    }
    if (m.done) {                                      // xong việc: dạo quanh
        if (A.path[i].empty() && (m.timer -= dt) <= 0) { const int t = randomLand(s, i, 8); if (t >= 0) go(s, i, t); m.timer = 3; }
        return;
    }
    switch (m.type) {
        case MIS_EXPLORE: {
            // đi qua lần lượt các điểm: đích đã chọn trước, sau đó các vùng ngẫu nhiên
            if (m.targetTile < 0 || dist(s, i, m.targetTile) < 2.5f) {
                if (m.targetTile >= 0) { m.progress += 0.2f; s.log(0, "Agent %s đã tới (%d, %d)", who.c_str(), m.targetTile % s.map.w, m.targetTile / s.map.w); }
                m.targetTile = randomLand(s, i, 60);
                if (m.progress >= 0.999f) { finish(s, m, true, who, "hoàn thành chuyến thám hiểm"); return; }
            }
            if (m.targetTile >= 0 && A.path[i].empty()) {
                go(s, i, m.targetTile);
                if (A.path[i].empty()) m.targetTile = -1;
            }
            break;
        }
        case MIS_SURVIVE: {
            m.progress = std::min(1.f, m.progress + s.dtYears(dt) / std::max(1.f, m.goal));
            if (A.path[i].empty() && (m.timer -= dt) <= 0) { const int t = randomLand(s, i, 10); if (t >= 0) go(s, i, t); m.timer = 2; }
            if (m.progress >= 1.f) finish(s, m, true, who, "đã sống sót qua thử thách");
            break;
        }
        case MIS_GATHER: {
            int t = m.targetTile;
            if (t < 0 || s.map.tiles[t].resource == R_NONE) { t = m.targetTile = findResource(s, i); m.timer = 1.2f; }
            if (t < 0) { if (A.path[i].empty()) { const int w = randomLand(s, i, 30); if (w >= 0) go(s, i, w); } break; }
            if (dist(s, i, t) > 1.4f) { if (A.path[i].empty()) go(s, i, t); break; }
            if ((m.timer -= dt) > 0) break;
            m.timer = 1.2f;
            Tile& tl = s.map.tiles[t];
            if (tl.resource == R_NONE) { m.targetTile = -1; break; }
            const int res = tl.resource;
            if (terrain::consumeResource(tl)) s.map.markDirty(t);
            m.progress = std::min(1.f, m.progress + 1.f / std::max(1.f, m.goal));
            if (Civ* owner = s.civ(s.map.tiles[t].ownerCivId)) owner->stock[res] += 1.f;
            if (m.progress >= 1.f) finish(s, m, true, who, "đã thu đủ tài nguyên");
            break;
        }
        case MIS_SETTLE: {
            if (m.targetTile < 0) m.targetTile = s.tileOf(A.x[i], A.y[i]);
            if (dist(s, i, m.targetTile) > 1.8f) { if (A.path[i].empty()) go(s, i, m.targetTile); break; }
            const Tile& tl = s.map.tiles[m.targetTile];
            if (tl.ownerCivId != 0 || s.map.bldAt[m.targetTile] >= 0 || tl.resource != R_NONE) {
                const int alt = randomLand(s, i, 18);    // đất đã có chủ: tìm chỗ khác quanh đó
                if (alt >= 0) m.targetTile = alt;
                if ((m.timer += 1) > 60) finish(s, m, false, who, "không tìm được đất trống để lập quốc");
                break;
            }
            std::vector<int> members;
            const int race = A.race[i];
            const float x = A.x[i], y = A.y[i];
            for (int k = 0; k < 9; k++) members.push_back(agentsys::spawn(s, race, x, y, 0, s.rng.rf(18, 30)));
            const int id = civsys::foundAt(s, race, m.targetTile, members);
            if (!id) { finish(s, m, false, who, "thế giới đã quá nhiều vương quốc"); break; }
            s.civs[id - 1].food = 150; s.civs[id - 1].stock[R_WOOD] = 80;
            m.targetCiv = (uint8_t)id;
            s.ag.civ[i] = (uint8_t)id;
            s.map.ownerDirty = true;
            finish(s, m, true, who, "đã lập một vương quốc mới");
            break;
        }
        case MIS_TEACH:
        case MIS_KING: {
            if (dist(s, i, tc->capital) > 4.f) { if (A.path[i].empty()) go(s, i, tc->capital); break; }
            A.civ[i] = tc->id;
            m.progress = std::min(1.f, m.progress + s.dtYears(dt) / (m.type == MIS_KING ? 8.f : 12.f));
            if (m.type == MIS_TEACH && tc->era + 1 < kEraCount)
                tc->research = std::min(s.cfg.eras[tc->era + 1].points, tc->research + 6.f * dt);
            if (A.path[i].empty() && (m.timer -= dt) <= 0) { const int t = randomLand(s, i, 3); if (t >= 0) go(s, i, t); m.timer = 3; }
            if (m.progress < 1.f) break;
            if (m.type == MIS_KING) {
                tc->intel = 0.95f;
                tc->stability = std::min(100.f, tc->stability + 25.f);
                tc->lastElection = s.year();
                s.log(3, "%s tôn %s làm vua", s.civName(tc->id).c_str(), who.c_str());
                finish(s, m, true, who, "đã lên ngôi");
            } else finish(s, m, true, who, "đã truyền dạy xong");
            break;
        }
        case MIS_DESTROY: {
            int best = -1;
            float bd = 1e9f;
            for (int bi = 0; bi < (int)s.blds.size(); bi++) {
                const Building& b = s.blds[bi];
                if (!b.alive || b.civ != m.targetCiv) continue;
                const float d = dist(s, i, b.tile) + (b.type == BLD_TOWNHALL && m.progress < 0.4f ? 25.f : 0.f);
                if (d < bd) { bd = d; best = bi; }
            }
            // lính địch phản kích
            for (int j = 0; j < (int)A.size(); j++) {
                if (A.civ[j] != m.targetCiv || A.role[j] != ROLE_SOLDIER) continue;
                const float dx = A.x[j] - A.x[i], dy = A.y[j] - A.y[i];
                if (dx * dx + dy * dy < 9.f) A.hp[i] -= 1.2f * dt;
            }
            if (best < 0) { civsys::collapse(s, *tc, "sụp đổ dưới tay một chiến binh đơn độc"); finish(s, m, true, who, "đã xóa sổ vương quốc mục tiêu"); break; }
            Building& b = s.blds[best];
            if (dist(s, i, b.tile) > 1.8f) { if (A.path[i].empty()) go(s, i, b.tile); break; }
            b.hp -= 30.f * dt;
            m.progress = std::min(0.95f, m.progress + 0.01f * dt);
            if (b.hp > 0) break;
            const bool hall = b.type == BLD_TOWNHALL;
            buildsys::destroy(s, best, 0);
            if (hall) { civsys::collapse(s, *tc, "sụp đổ khi Trung tâm bị phá hủy"); finish(s, m, true, who, "đã đánh sập thủ đô"); }
            break;
        }
        default: break;
    }
}

}  // namespace

const char* name(int type) {
    static const char* n[MIS_COUNT] = {"Thám hiểm", "Sinh tồn", "Thu thập tài nguyên", "Lập quốc", "Truyền dạy tri thức", "Làm vua", "Phá hủy vương quốc"};
    return type >= 0 && type < MIS_COUNT ? n[type] : "?";
}
const char* help(int type) {
    static const char* n[MIS_COUNT] = {"Đi tới đích rồi khám phá thêm các vùng khác", "Trụ được 20 năm", "Khai thác 40 đơn vị tài nguyên",
        "Đi tới đích và dựng một vương quốc mới", "Đến thủ đô, giúp nghiên cứu nhanh hơn", "Đến thủ đô, gây dựng uy tín rồi lên ngôi", "Phá công trình và thủ đô của vương quốc"};
    return type >= 0 && type < MIS_COUNT ? n[type] : "";
}
bool needsCiv(int type) { return type == MIS_TEACH || type == MIS_KING || type == MIS_DESTROY; }

int indexOf(const Sim& s, uint32_t id) {
    for (int i = 0; i < (int)s.ag.size(); i++)
        if (s.ag.controllerId[i] == id && !(s.ag.flags[i] & F_DEAD)) return i;
    return -1;
}

static int materialize(Sim& s, Mission& m, const std::string& agentName) {
    const int i = agentsys::spawn(s, m.race, m.spawnTile % s.map.w + 0.5f, m.spawnTile / s.map.w + 0.5f, 0, 25.f);
    s.ag.controllerId[i] = m.id;
    s.ag.flags[i] |= F_RL_CONTROLLED;
    s.ag.customName[i] = agentName;
    s.ag.hp[i] = s.cfg.races[m.race].hp * 3.f;
    return i;
}

uint32_t spawn(Sim& s, int type, int race, float x, float y, int targetCiv, int targetTile, const std::string& agentName, std::string& error) {
    if (type < 0 || type >= MIS_COUNT || race < 0 || race >= RACE_COUNT) { error = "Nhiệm vụ hoặc tộc không hợp lệ"; return 0; }
    if (!s.inMap(x, y)) { error = "Điểm đặt nằm ngoài bản đồ"; return 0; }
    if (needsCiv(type)) {
        const Civ* c = s.civ(targetCiv);
        if (!c || !c->alive) { error = "Hãy chọn vương quốc mục tiêu"; return 0; }
    }
    const int land = nearestLand(s, (int)x, (int)y);
    if (land < 0) { error = "Không có đất liền quanh điểm đặt"; return 0; }
    Mission m;
    m.id = s.nextMission++;
    m.type = (uint8_t)type; m.race = (uint8_t)race; m.targetCiv = (uint8_t)targetCiv;
    m.spawnTile = land;
    m.targetTile = targetTile >= 0 && targetTile < s.map.count() ? nearestLand(s, targetTile % s.map.w, targetTile / s.map.w) : -1;
    m.goal = type == MIS_SURVIVE ? 20.f : type == MIS_GATHER ? 40.f : 1.f;
    materialize(s, m, agentName.empty() ? "Agent" : agentName);
    s.missions.push_back(m);
    s.log(0, "Agent %s nhận nhiệm vụ: %s", agentName.c_str(), name(type));
    return m.id;
}

void remove(Sim& s, uint32_t id) {
    const int i = indexOf(s, id);
    if (i >= 0) { s.ag.controllerId[i] = 0; s.ag.flags[i] &= ~F_RL_CONTROLLED; }
    s.missions.erase(std::remove_if(s.missions.begin(), s.missions.end(), [&](const Mission& m) { return m.id == id; }), s.missions.end());
}

void update(Sim& s, float dt) {
    for (size_t k = 0; k < s.missions.size(); k++) {
        Mission& m = s.missions[k];
        const int i = indexOf(s, m.id);
        if (i >= 0) {
            s.missionNames[m.id] = s.ag.customName[i];
            step(s, m, i, dt);
        } else if ((m.timer += dt) > 8.f && !(m.done && m.failed)) {   // hồi sinh tại điểm đặt
            m.timer = 0; m.deaths++;
            const auto it = s.missionNames.find(m.id);
            materialize(s, m, it != s.missionNames.end() ? it->second : "Agent");
        }
    }
}

}  // namespace mission
}  // namespace wb
