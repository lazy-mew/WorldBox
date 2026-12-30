#include "systems/SaveLoad.hpp"

#include <fstream>
#include <memory>
#include <sstream>

#include "systems/BuildSystem.hpp"

namespace wb {
namespace {
const uint32_t kMagicV1 = 0x31584257;   // "WBX1"
const uint32_t kMagicV2 = 0x32584257;   // "WBX2"
const uint32_t kMagicV3 = 0x33584257;   // "WBX3"
const uint32_t kMagicV4 = 0x34584257;   // "WBX4"
const uint32_t kMagicV5 = 0x35584257;   // "WBX5": thêm pactBias (liên minh/xung đột do Chúa kích động)
const uint32_t kMagicV6 = 0x36584257;   // "WBX6": thêm trạng thái hệ tri thức
const uint32_t kMagicV7 = 0x37584257;   // "WBX7": kho tài nguyên riêng theo công trình
const uint32_t kMagicV9 = 0x39584257;   // "WBX9": xã hội + nhiệm vụ agent
const uint32_t kMagicV8 = 0x38584257;   // "WBX8": binh chủng và hạm đội
const uint32_t kMagicV10 = 0x41584257;  // "WBXA": lãnh thổ khu định cư
const uint32_t kMagicV11 = 0x42584257;  // "WBXB": địa hình mở rộng, thiên tai, cướp/phù thủy, thương mại
const uint32_t kMagicV12 = 0x43584257;  // "WBXC": intel, đường hành quân, chiếm đóng

template <class T> void wr(std::ostream& o, const T& v) { o.write((const char*)&v, sizeof(T)); }
template <class T> bool rd(std::istream& i, T& v) { i.read((char*)&v, sizeof(T)); return (bool)i; }
template <class T> void wrVec(std::ostream& o, const std::vector<T>& v) {
    uint64_t n = v.size(); wr(o, n);
    if (n) o.write((const char*)v.data(), n * sizeof(T));
}
template <class T> bool rdVec(std::istream& i, std::vector<T>& v) {
    uint64_t n; if (!rd(i, n) || n > (1ull << 28)) return false;
    v.resize(n);
    if (n) i.read((char*)v.data(), n * sizeof(T));
    return (bool)i;
}
void wrString(std::ostream& o, const std::string& v) {
    uint32_t n = (uint32_t)v.size(); wr(o, n); o.write(v.data(), n);
}
bool rdString(std::istream& i, std::string& v) {
    uint32_t n; if (!rd(i, n) || n > 4096) return false;
    v.resize(n); if (n) i.read(v.data(), n); return (bool)i;
}

struct LegacyBuilding {
    uint8_t type = 0, civ = 0;
    bool alive = false, done = false;
    int32_t tile = 0;
    float hp = 0, maxhp = 0;
    float progress = 0;
    int32_t slots = 0, workers = 0;
};

void wrBuilding(std::ostream& o, const Building& b) {
    wr(o, b.type); wr(o, b.civ); wr(o, b.alive); wr(o, b.done); wr(o, b.tile);
    wr(o, b.hp); wr(o, b.maxhp); wr(o, b.progress); wr(o, b.slots); wr(o, b.workers);
    wr(o, b.stock);
}

bool rdBuilding(std::istream& i, Building& b) {
    if (!rd(i, b.type) || !rd(i, b.civ) || !rd(i, b.alive) || !rd(i, b.done) || !rd(i, b.tile)) return false;
    if (!rd(i, b.hp) || !rd(i, b.maxhp) || !rd(i, b.progress) || !rd(i, b.slots) || !rd(i, b.workers)) return false;
    if (!rd(i, b.stock)) return false;
    return true;
}
}  // namespace



bool writeSim(const Sim& s, std::ostream& o) {
    wr(o, kMagicV12);                                  // phiên bản file mới nhất
    wr(o, s.seed); wr(o, s.map.w); wr(o, s.map.h); wr(o, s.time);

    wrVec(o, s.map.tiles);
    wrVec(o, s.map.settlementOwner);
    wrVec(o, s.civs);

    o.write((const char*)s.rel, sizeof(s.rel));
    o.write((const char*)s.war, sizeof(s.war));
    o.write((const char*)s.warSince, sizeof(s.warSince));
    o.write((const char*)s.metTrade, sizeof(s.metTrade));
    o.write((const char*)s.friction, sizeof(s.friction));   // trước đây bị bỏ sót

    uint64_t bn = s.blds.size(); wr(o, bn);
    for (const Building& b : s.blds) wrBuilding(o, b);

    uint64_t n = s.ag.size(); wr(o, n);
    s.ag.eachCore([&](const auto& v) {
        using V = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<V, std::vector<std::string>>) {
            uint64_t n = v.size(); wr(o, n);
            for (const std::string& name : v) wrString(o, name);
        } else if constexpr (!std::is_same_v<V, std::vector<std::vector<int32_t>>>) {
            wrVec(o, v);
        }
    });

    uint64_t hn = s.history.size(); wr(o, hn);
    for (const HistEntry& h : s.history) {
        wr(o, h.year); wr(o, h.kind);
        uint32_t len = (uint32_t)h.text.size(); wr(o, len);
        o.write(h.text.data(), len);
    }
    wrVec(o, s.popHist);
    wrVec(o, s.animals);
    o.write((const char*)s.pactBias, sizeof(s.pactBias));
    if (!s.knowledge.write(o)) return false;

    wrVec(o, s.ag.soldierClass); wrVec(o, s.ag.soldierTier);
    wrVec(o, s.ag.weaponType);   wrVec(o, s.ag.armorTier);

    uint64_t shipCount = s.fleet.size(); wr(o, shipCount);
    for (const NavalShip& ship : s.fleet) {
        wr(o, ship.x); wr(o, ship.y); wr(o, ship.hp); wr(o, ship.cooldown);
        wr(o, ship.civ); wr(o, ship.tier); wr(o, ship.targetCiv); wr(o, ship.targetTile);
        wrVec(o, ship.path);
    }

    wrVec(o, s.extra); wrVec(o, s.missions); wr(o, s.nextMission); wr(o, s.autoRenew);
    uint64_t names = s.missionNames.size(); wr(o, names);
    for (const auto& kv : s.missionNames) { wr(o, kv.first); wrString(o, kv.second); }

    wrVec(o, s.feat); wrVec(o, s.ruins); wrVec(o, s.lairs); wrVec(o, s.towers);
    wrVec(o, s.zones); wrVec(o, s.rogues); wrVec(o, s.shots); wrVec(o, s.priceHistory);
    wr(o, s.disasters); wr(o, s.showRoutes);

    // ---- V12: đường hành quân, intel, chiếm đóng ----
    wr(o, s.showMarchRoutes);

    // intel: ghi level trước (256x256 byte), rồi struct đầy đủ cho các cặp level > 0
    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            wr(o, s.intel[a][b].level);
    for (int a = 0; a < 256; a++)
        for (int b = 0; b < 256; b++)
            if (s.intel[a][b].level > 0)
                wr(o, s.intel[a][b]);

    // marchRoutes
    uint64_t mrCount = s.marchRoutes.size(); wr(o, mrCount);
    for (const MarchRoute& mr : s.marchRoutes) {
        wr(o, mr.fromCiv); wr(o, mr.toCiv);
        wr(o, mr.fromTile); wr(o, mr.toTile);
        wr(o, mr.progress); wr(o, mr.active);
        wrVec(o, mr.path);
    }

    // occupations
    uint64_t occCount = s.occupations.size(); wr(o, occCount);
    for (const Occupation& occ : s.occupations) {
        wr(o, occ.centerTile); wr(o, occ.attackerCiv);
        wr(o, occ.defenderCiv); wr(o, occ.progress);
    }

    return (bool)o;
}

bool readSim(Sim& s, std::istream& in) {
    uint32_t magic; int w, h;
    if (!rd(in, magic) || (magic != kMagicV1 && magic != kMagicV2 && magic != kMagicV3 &&
                           magic != kMagicV4 && magic != kMagicV5 && magic != kMagicV6 &&
                           magic != kMagicV7 && magic != kMagicV8 && magic != kMagicV9 &&
                           magic != kMagicV10 && magic != kMagicV11 && magic != kMagicV12)) return false;
    const bool hasControllerIds = magic >= kMagicV2;

    auto tp = std::make_unique<Sim>();   // heap: Sim có mảng lớn, tránh tràn stack
    Sim& t = *tp;
    t.cfg = s.cfg;
    t.knowledge.setConfig(s.knowledge.config());

    rd(in, t.seed); rd(in, w); rd(in, h); rd(in, t.time);
    if (w <= 0 || h <= 0 || w > 2048 || h > 2048) return false;
    t.map.init(w, h);

    if (!rdVec(in, t.map.tiles) || (int)t.map.tiles.size() != w * h) return false;
    if (magic >= kMagicV10 &&
        (!rdVec(in, t.map.settlementOwner) ||
         static_cast<int>(t.map.settlementOwner.size()) != w * h)) return false;

    if (!rdVec(in, t.civs)) return false;

    in.read((char*)t.rel, sizeof(t.rel));
    in.read((char*)t.war, sizeof(t.war));
    in.read((char*)t.warSince, sizeof(t.warSince));
    in.read((char*)t.metTrade, sizeof(t.metTrade));
    if (magic >= kMagicV12) {
        in.read((char*)t.friction, sizeof(t.friction));
    } else {
        std::memset(t.friction, 0, sizeof(t.friction));
    }

    if (magic >= kMagicV7) {
        uint64_t bn; if (!rd(in, bn) || bn > (1ull << 28)) return false;
        t.blds.resize((size_t)bn);
        for (Building& b : t.blds) if (!rdBuilding(in, b)) return false;
    } else {
        std::vector<LegacyBuilding> legacy;
        if (!rdVec(in, legacy)) return false;
        t.blds.resize(legacy.size());
        for (size_t i = 0; i < legacy.size(); i++) {
            Building& b = t.blds[i];
            b.type = legacy[i].type; b.civ = legacy[i].civ;
            b.alive = legacy[i].alive; b.done = legacy[i].done;
            b.tile = legacy[i].tile; b.hp = legacy[i].hp; b.maxhp = legacy[i].maxhp;
            b.progress = legacy[i].progress; b.slots = legacy[i].slots; b.workers = legacy[i].workers;
            std::memset(b.stock, 0, sizeof(b.stock));
        }
    }

    uint64_t n;
    if (!rd(in, n) || n > (1ull << 28)) return false;
    bool ok = true;
    t.ag.eachCore([&](auto& v) {
        using V = std::decay_t<decltype(v)>;
        if constexpr (std::is_same_v<V, std::vector<std::vector<int32_t>>>) {
            v.assign(n, {});
        } else if constexpr (std::is_same_v<V, std::vector<std::string>>) {
            v.assign(n, {});
            if (magic >= kMagicV4) {
                uint64_t nn; ok = ok && rd(in, nn) && nn == n;
                if (ok) for (std::string& name : v) ok = ok && rdString(in, name);
            }
        } else if constexpr (std::is_same_v<V, std::vector<uint32_t>>) {
            if (hasControllerIds) ok = ok && rdVec(in, v) && v.size() == n;
            else v.assign(n, 0);
        } else {
            ok = ok && rdVec(in, v) && v.size() == n;
        }
    });
    if (!ok) return false;

    uint64_t hn; if (!rd(in, hn)) return false;
    for (uint64_t k = 0; k < hn && in; k++) {
        HistEntry e; uint32_t len;
        rd(in, e.year); rd(in, e.kind); rd(in, len);
        if (len > 4096) return false;
        e.text.resize(len); in.read(&e.text[0], len);
        t.history.push_back(std::move(e));
    }

    if (!rdVec(in, t.popHist)) return false;
    if (magic >= kMagicV3 && !rdVec(in, t.animals)) return false;
    if (magic >= kMagicV5) in.read((char*)t.pactBias, sizeof(t.pactBias));
    if (magic >= kMagicV6 && !t.knowledge.read(in)) return false;
    if (!in) return false;

    if (magic >= kMagicV8) {
        if (!rdVec(in, t.ag.soldierClass) || t.ag.soldierClass.size() != n ||
            !rdVec(in, t.ag.soldierTier) || t.ag.soldierTier.size() != n ||
            !rdVec(in, t.ag.weaponType) || t.ag.weaponType.size() != n ||
            !rdVec(in, t.ag.armorTier) || t.ag.armorTier.size() != n) return false;
        uint64_t shipCount;
        if (!rd(in, shipCount) || shipCount > (1ull << 20)) return false;
        t.fleet.resize((size_t)shipCount);
        for (NavalShip& ship : t.fleet) {
            if (!rd(in, ship.x) || !rd(in, ship.y) || !rd(in, ship.hp) || !rd(in, ship.cooldown) ||
                !rd(in, ship.civ) || !rd(in, ship.tier) || !rd(in, ship.targetCiv) ||
                !rd(in, ship.targetTile) || !rdVec(in, ship.path)) return false;
        }
    } else {
        t.ag.soldierClass.assign(n, UNIT_NONE);
        t.ag.soldierTier.assign(n, 0);
        t.ag.weaponType.assign(n, WEAPON_NONE);
        t.ag.armorTier.assign(n, 0);
    }

    if (magic >= kMagicV9) {
        uint64_t names;
        if (!rdVec(in, t.extra) || t.extra.size() != 256 || !rdVec(in, t.missions) ||
            !rd(in, t.nextMission) || !rd(in, t.autoRenew) || !rd(in, names) || names > 100000) return false;
        for (uint64_t k = 0; k < names; k++) {
            uint32_t id; std::string nm;
            if (!rd(in, id) || !rdString(in, nm)) return false;
            t.missionNames[id] = nm;
        }
    }

    if (magic >= kMagicV11) {
        if (!rdVec(in, t.feat) || !rdVec(in, t.ruins) || !rdVec(in, t.lairs) || !rdVec(in, t.towers) ||
            !rdVec(in, t.zones) || !rdVec(in, t.rogues) || !rdVec(in, t.shots) || !rdVec(in, t.priceHistory) ||
            !rd(in, t.disasters) || !rd(in, t.showRoutes)) return false;
    }

    // ---- V12: đường hành quân, intel, chiếm đóng ----
    if (magic >= kMagicV12) {
        if (!rd(in, t.showMarchRoutes)) return false;

        // intel: level trước
        for (int a = 0; a < 256; a++)
            for (int b = 0; b < 256; b++) {
                uint8_t lvl;
                if (!rd(in, lvl)) return false;
                t.intel[a][b] = CivIntel{};
                t.intel[a][b].level = lvl;
            }
        // rồi struct đầy đủ cho các cặp level > 0
        for (int a = 0; a < 256; a++)
            for (int b = 0; b < 256; b++)
                if (t.intel[a][b].level > 0)
                    if (!rd(in, t.intel[a][b])) return false;

        // marchRoutes
        uint64_t mrCount;
        if (!rd(in, mrCount) || mrCount > (1ull << 20)) return false;
        t.marchRoutes.resize((size_t)mrCount);
        for (MarchRoute& mr : t.marchRoutes) {
            if (!rd(in, mr.fromCiv) || !rd(in, mr.toCiv) ||
                !rd(in, mr.fromTile) || !rd(in, mr.toTile) ||
                !rd(in, mr.progress) || !rd(in, mr.active) ||
                !rdVec(in, mr.path)) return false;
        }

        // occupations
        uint64_t occCount;
        if (!rd(in, occCount) || occCount > (1ull << 20)) return false;
        t.occupations.resize((size_t)occCount);
        for (Occupation& occ : t.occupations) {
            if (!rd(in, occ.centerTile) || !rd(in, occ.attackerCiv) ||
                !rd(in, occ.defenderCiv) || !rd(in, occ.progress)) return false;
        }
    }

    if (!in) return false;

    // dựng lại dữ liệu dẫn xuất
    t.freeBld.clear();
    for (int bi = 0; bi < (int)t.blds.size(); bi++) {
        if (t.blds[bi].alive) t.map.bldAt[t.blds[bi].tile] = bi;
        else t.freeBld.push_back(bi);
    }
    for (int i = 0; i < (int)t.ag.size(); i++) {
        t.ag.goal[i] = -1; t.ag.target[i] = -1;
        t.ag.state[i] = S_IDLE;
        t.ag.flags[i] &= ~F_NEEDPATH;
    }

    t.ag.visitedCiv.assign(n, 0);
    t.lastYear = t.year();
    t.lifeYear = t.year();
    t.frontierYear = t.year();
    t.currents.init(t.seed, w, h);
    t.animalVel.clear();
    t.rng = Rng(t.seed + (uint64_t)t.time);
    buildsys::recount(t);
    buildsys::recomputeTerritory(t);
    t.knowledge.rebuildDerivedState(t);
    t.map.dirtyAll = true;
    s = std::move(t);
    return true;
}

bool saveGame(const Sim& s, const std::string& path) {
    std::ofstream o(path, std::ios::binary);
    return o && writeSim(s, o);
}

bool loadGame(Sim& s, const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    return in && readSim(s, in);
}

}  // namespace wb
