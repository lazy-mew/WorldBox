#include "systems/Sim.hpp"

#include <cstdio>

#include "systems/AgentAI.hpp"
#include "systems/AnimalSystem.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/CivSystem.hpp"
#include "systems/FireSystem.hpp"
#include "systems/TerrainGen.hpp"

#include "systems/LifeSystem.hpp"

#include "systems/FrontierSystem.hpp"

namespace wb {

void SpatialHash::rebuild(const Agents& a, int W, int H) {
    cw = (W + kCell - 1) / kCell; ch = (H + kCell - 1) / kCell;
    const int cells = cw * ch, n = (int)a.size();
    start.assign(cells + 1, 0);
    items.resize(n);
    std::vector<int32_t> cellOf(n);
    for (int i = 0; i < n; i++) {
        int cx = std::clamp((int)(a.x[i] / kCell), 0, cw - 1), cy = std::clamp((int)(a.y[i] / kCell), 0, ch - 1);
        cellOf[i] = cy * cw + cx;
        start[cellOf[i] + 1]++;
    }
    for (int c = 0; c < cells; c++) start[c + 1] += start[c];
    std::vector<int32_t> fill(start.begin(), start.end() - 1);
    for (int i = 0; i < n; i++) items[fill[cellOf[i]]++] = i;
}

Sim::Sim() {
    cfg = Config::defaults();
    std::memset(rel, 0, sizeof(rel));
    std::memset(war, 0, sizeof(war));
    std::memset(warSince, 0, sizeof(warSince));
    std::memset(friction, 0, sizeof(friction));
    std::memset(pactBias, 0, sizeof(pactBias));
    std::memset(metTrade, 0, sizeof(metTrade));
    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            intel[a][b] = CivIntel{};
}

void Sim::newWorld(uint64_t sd, int size, bool autoSp, WorldLayout layout,
                   std::array<int, RACE_COUNT> startingPopulation) {
    seed = sd;
    cfg.mapSize = size;
    rng = Rng(sd);
    map.init(size, size);
    time = 0; lastYear = 0; tickCount = 0;
    civs.clear(); blds.clear(); freeBld.clear(); ag.clear(); cache.clear();
    caravans.clear();marchRoutes.clear();occupations.clear(); fleet.clear(); fx.clear(); storms.clear(); meteors.clear(); animals.clear(); animalVel.clear(); history.clear(); popHist.clear(); flows.clear();
    tNaval = 0;
    extra.assign(256, CivExtra{}); missions.clear(); missionNames.clear(); nextMission = kMissionIdBase; tLife = 0; lifeYear = 0;
    feat.clear(); ruins.clear(); lairs.clear(); towers.clear(); zones.clear(); rogues.clear(); shots.clear();
    priceHistory.clear(); tFrontier = 0; frontierYear = 0;
    tEcon = tPlan = tFound = tTerr = tNature = tAnimal = tFarmAnimals = 0;
    std::memset(rel, 0, sizeof(rel));
    std::memset(war, 0, sizeof(war));
    std::memset(warSince, 0, sizeof(warSince));
    std::memset(friction, 0, sizeof(friction));
    std::memset(pactBias, 0, sizeof(pactBias));
    std::memset(metTrade, 0, sizeof(metTrade));
    for (int a = 0; a < 256; a++)
    for (int b = 0; b < 256; b++)
        intel[a][b] = CivIntel{};
    knowledge.reset();
    terrain::generate(*this, sd, layout);
    currents.init(sd, size, size);
    rng = Rng(sd * 31 + 7);
    animalsys::seedWild(*this);
    log(0, "Thế giới được tạo ra (seed %llu)", (unsigned long long)sd);
    if (autoSp) autoSpawn(startingPopulation);
    frontier::generate(*this);
}

void Sim::autoSpawn(int perRace) {
    std::array<int, RACE_COUNT> counts{};
    counts.fill(std::max(0, perRace) * 2);
    autoSpawn(counts);
}

void Sim::autoSpawn(const std::array<int, RACE_COUNT>& perRace) {
    for (int r = 0; r < RACE_COUNT; r++) {
        const int total = std::clamp(perRace[r], 0, 500);
        const int groups = std::min(2, total);
        int remaining = total;
        for (int group = 0; group < groups; group++) {
            const int groupsLeft = groups - group;
            const int groupSize = (remaining + groupsLeft - 1) / groupsLeft;
            bool found = false;
            for (int tries = 0; tries < 4000; tries++) {
                const int x = rng.range(map.w / 10, map.w - map.w / 10);
                const int y = rng.range(map.h / 10, map.h - map.h / 10);
                const Tile& t = map.tiles[map.idx(x, y)];
                if (t.height < 3 || t.height > 55 || t.ownerCivId != 0 || t.resource != R_NONE) continue;
                bool good = false;
                switch (r) {
                    case RACE_HUMAN: good = t.biome == B_PLAINS; break;
                    case RACE_ELF: good = t.biome == B_JUNGLE || t.biome == B_PLAINS; break;
                    case RACE_ORC: good = t.biome == B_DESERT || t.biome == B_VOLCANIC || t.biome == B_PLAINS; break;
                    case RACE_DWARF: good = t.height >= 25 || t.biome == B_PLAINS; break;
                }
                if (!good) continue;
                bool far = true;
                for (int i = 0; i < (int)ag.size(); i++) {
                    const float dx = ag.x[i] - x, dy = ag.y[i] - y;
                    if (dx * dx + dy * dy < (map.w / 6.5f) * (map.w / 6.5f)) { far = false; break; }
                }
                if (!far && tries < 3000) continue;
                for (int k = 0; k < groupSize; k++)
                    agentsys::spawn(*this, r, x + rng.rf(0.2f, 1.8f), y + rng.rf(0.2f, 1.8f), 0, rng.rf(16, 30));
                found = true;
                break;
            }
            if (!found) break;
            remaining -= groupSize;
        }
    }
}

void Sim::log(uint8_t kind, const char* fmt, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    HistEntry e;
    e.year = year(); e.kind = kind; e.text = buf;
    history.push_back(std::move(e));
    if (history.size() > 800) history.erase(history.begin(), history.begin() + 200);
}

std::string Sim::civName(int id) const {
    const Civ* c = civ(id);
    if (!c) return "Vô chủ";
    const GovDef& g = cfg.govs[c->gov];
    std::string title = g.title;
    if (c->pop >= 220 && (c->gov == GOV_FEUDAL || c->gov == GOV_MONARCHY)) title = "Đế chế";
    return title + " " + cfg.races[c->race].name + " " + c->name;
}

int Sim::aliveCivs() const {
    int n = 0;
    for (const Civ& c : civs) n += c.alive;
    return n;
}

FlowField* Sim::getFlow(int target, PathMode mode) {
    for (FlowField& f : flows)
        if (f.target == target && f.mode == mode && time - f.builtAt < 25.0) return &f;
    int slot = -1;
    if (flows.size() < 6) { flows.emplace_back(); slot = (int)flows.size() - 1; }
    else {
        double oldest = 1e18;
        for (int i = 0; i < (int)flows.size(); i++) if (flows[i].builtAt < oldest) { oldest = flows[i].builtAt; slot = i; }
    }
    flows[slot].build(map, target, mode);
    flows[slot].builtAt = time;
    return &flows[slot];
}

void Sim::step(float dt) {
    time += dt;
    tickCount++;
    sh.rebuild(ag, map.w, map.h);
    agentsys::update(*this, dt);
    buildsys::updateDefenses(*this, dt);
    civsys::update(*this, dt);
    life::update(*this, dt);
    mission::update(*this, dt);
    frontier::update(*this, dt);
    firesys::update(*this, dt);
    agentsys::sweepDead(*this);
    animalsys::update(*this, dt);
    knowledge.update(*this, dt);
    for (const knowledge::KnowledgeEvent& e : knowledge.drainEvents()) {
        const std::string name = civName(e.civ);
        log(2, "%s: %s", name.c_str(), e.text.c_str());
    }
}

}  // namespace wb
