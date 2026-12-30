#pragma once
// Sim: toàn bộ trạng thái thế giới (bản đồ, vương quốc, công trình, cư dân...) + vòng lặp cập nhật.
#include <array>
#include <map>
#include "systems/FrontierData.hpp"
#include "systems/MissionSystem.hpp"
#include <cstdarg>

#include "core/Agents.hpp"
#include "core/Config.hpp"
#include "core/WorldMap.hpp"
#include "systems/OceanCurrents.hpp"
#include "systems/Pathfinding.hpp"
#include "systems/knowledge/KnowledgeSystem.hpp"

namespace wb {


struct Building {
    uint8_t type = 0, civ = 0;
    bool alive = false, done = false;
    int32_t tile = 0;
    float hp = 0, maxhp = 0;
    float progress = 0;     // công đã làm (giây-thợ)
    int32_t slots = 0;      // số nhà nghiên cứu đang làm việc tại đây
    int32_t workers = 0;    // số thợ đang xây
    float stock[R_COUNT] = {0}; // kho tài nguyên riêng của công trình
};

struct Occupation {
    int centerTile = -1;          // tâm khu định cư bị chiếm
    uint8_t attackerCiv = 0;      // vương quốc tấn công
    uint8_t defenderCiv = 0;      // vương quốc bị tấn công
    float progress = 0.f;         // 0..1
};

struct Civ {
    uint8_t id = 0;
    bool alive = false;
    uint8_t race = 0, gov = GOV_TRIBAL, era = 0, equipTier = 0;
    char name[32] = {0};
    RGB color;
    int32_t capital = -1;
    float stock[R_COUNT] = {0};
    float food = 0;
    float research = 0;         // điểm nghiên cứu hướng tới kỷ nguyên kế tiếp
    float craft = 0;            // tiến độ chế tạo bộ vũ khí mới (0 = nhàn rỗi)
    uint8_t discovered = 3;     // bitmask theo Res: gỗ (bit1) đã biết
    float stability = 60;
    float intel = 0.6f;         // trí tuệ của người dẫn đầu -> chọn thuật toán đi đường
    int32_t pop = 0, adults = 0, soldiers = 0, scholars = 0, capacity = 0;
    float researchRate = 0, buildResearch = 0, craftRate = 0, trainRate = 0, tradeRate = 0, foodRate = 0;
    float wanted[R_COUNT] = {0};          // thiếu hụt tài nguyên (AI khai thác theo đây)
    int32_t bcount[BLD_COUNT] = {0};
    int32_t needSoldiers = 0, needScholars = 0;
    int32_t foundedYear = 0, govSince = 0, lastElection = 0, tradeCd = 0;
    int32_t warTarget = -1;               // ô mục tiêu của quân đội
    uint8_t warEnemy = 0;
    bool atWar = false, starving = false;
    float weariness = 0;
    int32_t peakPop = 0, casualties = 0;
    float plannerT = 0;
};

struct CivExtra {   // trạng thái xã hội/quân sự, lưu ở khối riêng để đọc được file lưu cũ
    float birthAcc = 0, veterancy = 0, musterUntil = 0;
    int32_t goldenYears = 0;
};

struct CivCache {   // dựng lại mỗi giây, không lưu file
    std::vector<int32_t> dropoffs, houses, sites, research, military;
};

struct Caravan {    // đoàn buôn / thuyền buôn
    float x = 0, y = 0;
    uint8_t from = 0, to = 0, res = 0, backRes = 0;
    bool sea = false, returning = false;
    float amount = 0, backAmount = 0;
    std::vector<int32_t> path, route;   // route: đường đi gốc (dùng để quay về)
    int32_t startTile = -1;
};

struct NavalShip {
    float x = 0, y = 0, hp = 100, cooldown = 0;
    uint8_t civ = 0, tier = 0;
    int32_t targetCiv = 0, targetTile = -1;
    std::vector<int32_t> path;
};

struct Effect {     // hiệu ứng thị giác tạm thời
    enum Type : uint8_t { LIGHTNING, EXPLOSION, BLESS, SPARK } type = LIGHTNING;
    float x = 0, y = 0, t = 0, ttl = 1, r = 1;
};

struct Storm { float x = 0, y = 0, vx = 0, vy = 0, r = 10, ttl = 40; };
struct Meteor { float x = 0, y = 0, t = 1; };
struct Animal {
    float x = 0, y = 0;
    uint8_t kind = 0;
    uint8_t civ = 0;
    float age = 0;
    float hp = 20;
};

struct HistEntry { int year = 0; uint8_t kind = 0; std::string text; };   // kind: 0 chung, 1 chiến tranh, 2 công nghệ, 3 chính trị, 4 thiên tai, 5 giao thương

struct PopSample { int year = 0; int race[RACE_COUNT] = {0}; int civs = 0; };

// Bảng băm không gian: truy vấn cư dân lân cận nhanh (chiến đấu, tháp canh...)
struct SpatialHash {
    static constexpr int kCell = 8;
    int cw = 0, ch = 0;
    std::vector<int32_t> start, items;
    void rebuild(const Agents& a, int W, int H);
    template <class F> void query(float x, float y, float r, F&& f) const {
        int x0 = std::max(0, (int)((x - r) / kCell)), x1 = std::min(cw - 1, (int)((x + r) / kCell));
        int y0 = std::max(0, (int)((y - r) / kCell)), y1 = std::min(ch - 1, (int)((y + r) / kCell));
        for (int cy = y0; cy <= y1; cy++)
            for (int cx = x0; cx <= x1; cx++) {
                int c = cy * cw + cx;
                for (int k = start[c]; k < start[c + 1]; k++) f(items[k]);
            }
    }
};

struct CivIntel {
    uint8_t level = 0;          // 0 chưa biết, 1 sơ bộ, 2 khá, 3 rõ, 4 chi tiết
    uint8_t gov = 0, era = 0;
    uint8_t atWar = 0, warEnemy = 0;
    int32_t capital = -1;
    int32_t lastSeenYear = -1;
    int32_t pop = 0;
    float armyPower = 0.f;
    float food = 0.f;
    float stability = 0.f;
    float stock[R_COUNT] = {};  // snapshot kho tài nguyên
};

struct Sim {
    Config cfg;
    knowledge::KnowledgeSystem knowledge;
    WorldMap map;
    Rng rng{1};
    uint64_t seed = 1;
    double time = 0;
    int lastYear = 0;

    std::vector<Civ> civs;                     // civs[id-1]
    int8_t rel[256][256];                      // quan hệ -100..100
    uint8_t war[256][256];                     // 1 = đang chiến tranh
    int16_t warSince[256][256];
    int8_t pactBias[256][256];                 // thiên hướng quan hệ do Chúa kích động (liên minh > 0, xung đột < 0)
    float friction[256][256];                  // độ tiếp giáp biên giới
    uint8_t metTrade[256][256];                // đã ghi sử về giao thương lần đầu
    CivIntel intel[256][256]; 

    std::vector<Building> blds;
    std::vector<int32_t> freeBld;
    std::vector<NavalShip> fleet;
    Agents ag;
    std::vector<CivCache> cache;
    std::vector<Caravan> caravans;
    std::vector<MarchRoute> marchRoutes;
    std::vector<Occupation> occupations;
    std::vector<Effect> fx;
    std::vector<Storm> storms;
    std::vector<Meteor> meteors;
    std::vector<Animal> animals;
    std::vector<Flow> animalVel;               // vận tốc tạm của động vật (bỏ chạy / săn mồi), không lưu file
    OceanCurrents currents;                    // dòng hải lưu cho tàu thuyền (dựng lại từ seed)
    std::vector<HistEntry> history;
    std::vector<PopSample> popHist;

    std::vector<CivExtra> extra = std::vector<CivExtra>(256);
    std::vector<Mission> missions;
    std::map<uint32_t, std::string> missionNames;
    uint32_t nextMission = kMissionIdBase;
    bool autoRenew = true;                     // tộc biến mất sẽ có đoàn du mục mới
    float tLife = 0;
    int lifeYear = 0;

    // địa hình mở rộng, thiên tai, cướp/phù thủy, đạn, thương mại
    std::vector<uint8_t> feat;
    std::vector<int32_t> ruins, lairs, towers;
    std::vector<Zone> zones;
    std::vector<Rogue> rogues;
    std::vector<Shot> shots;
    std::vector<PriceSample> priceHistory;
    bool disasters = true, showRoutes = true;
    bool showMarchRoutes = true; 
    float tFrontier = 0;
    int frontierYear = 0;

    SpatialHash sh;
    PathService paths;
    std::vector<FlowField> flows;

    // bộ đếm thời gian nội bộ
    float tEcon = 0, tPlan = 0, tFound = 0, tTerr = 0, tNature = 0, tAnimal = 0, tFarmAnimals = 0, tNaval = 0;
    int tickCount = 0;
    int deathsThisYear = 0, birthsThisYear = 0;

    Sim();
    void newWorld(uint64_t seed, int size, bool autoSpawn,
                  WorldLayout layout = WorldLayout::Greatland,
                  std::array<int, RACE_COUNT> startingPopulation = {12, 12, 12, 12});
    void step(float dt);

    int year() const { return (int)(time / cfg.yearSeconds); }
    float dtYears(float dt) const { return dt / cfg.yearSeconds; }
    Civ* civ(int id) { return (id > 0 && id <= (int)civs.size()) ? &civs[id - 1] : nullptr; }
    const Civ* civ(int id) const { return (id > 0 && id <= (int)civs.size()) ? &civs[id - 1] : nullptr; }

    void log(uint8_t kind, const char* fmt, ...);
    std::string civName(int id) const;       // "Vương quốc Yêu tinh Faeadriel"
    int aliveCivs() const;
    int totalPop() const { return (int)ag.size(); }

    // tiện ích
    bool inMap(float x, float y) const { return x >= 0 && y >= 0 && x < map.w && y < map.h; }
    int tileOf(float x, float y) const { return map.idx((int)x, (int)y); }
    FlowField* getFlow(int target, PathMode mode);

    // rải dân ban đầu: mỗi tộc một nhóm ở nơi phù hợp
    void autoSpawn(int perRace);
    void autoSpawn(const std::array<int, RACE_COUNT>& perRace);
};

}  // namespace wb
