// Kiểm thử dài hạn: thế giới phải tiếp tục phát triển, nhiệm vụ agent phải làm được, lưu/tải không mất dữ liệu.
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <cstdlib>

#include <algorithm>
#include "systems/AgentIntegration.hpp"
#include "systems/FrontierSystem.hpp"
#include "systems/MissionSystem.hpp"
#include "systems/SaveLoad.hpp"
#include "systems/Sim.hpp"
#include "systems/knowledge/KnowledgeConfig.hpp"

using namespace wb;

static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { fails++; std::printf("  [LỖI] "); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void run(Sim& s, int years) {
    const float dt = 1.0f / s.cfg.ticksPerSecond;
    const int end = s.year() + years;
    while (s.year() < end) s.step(dt);
}

static void report(Sim& s) {
    int era = 0, soldiers = 0, maxCap = 0;
    for (const Civ& c : s.civs) if (c.alive) { era += c.era; soldiers += c.soldiers; maxCap = c.pop > maxCap ? c.pop : maxCap; }
    int wars = 0, golden = 0, colonies = 0, plagues = 0;
    for (const auto& h : s.history) {
        wars += h.text.find("tuyên chiến") != std::string::npos;
        golden += h.text.find("hoàng kim") != std::string::npos;
        colonies += h.text.find("thuộc địa") != std::string::npos;
        plagues += h.text.find("Dịch bệnh") != std::string::npos;
    }
    std::printf("  năm %4d: dân %5zu nước %2d lính %4d kỷ TB %.1f nước lớn nhất %4d | chiến %d hoàng kim %d thuộc địa %d dịch %d\n",
                s.year(), s.ag.size(), s.aliveCivs(), soldiers, s.aliveCivs() ? (float)era / s.aliveCivs() : 0.f, maxCap, wars, golden, colonies, plagues);
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    const uint64_t seed = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 1;
    const int years = argc > 2 ? std::atoi(argv[2]) : 200;
    auto sp = std::make_unique<Sim>();
    Sim& s = *sp;
    s.cfg.loadFile(std::string(WB_ASSET_DIR) + "/config/game.json");
    auto kc = knowledge::KnowledgeConfig::defaults();
    std::string kerr;
    CHECK(kc.loadFile(std::string(WB_ASSET_DIR) + "/knowledge.json", &kerr), "%s", kerr.c_str());
    s.knowledge.setConfig(std::move(kc));
    s.newWorld(seed, 256, true);
    std::printf("== Dài hạn, seed %llu\n", (unsigned long long)seed);
    for (int y = 25; y <= years; y += 25) {
        run(s, 25); report(s);
        CHECK(s.ag.size() >= 40, "dân số quá thấp ở năm %d: %zu", s.year(), s.ag.size());
    }

    std::printf("== Thế giới mở rộng\n");
    {
        int seen = 0, routesMax = 0;
        for (int k = 0; k < 20; k++) { run(s, 1); seen += !s.caravans.empty(); routesMax = std::max(routesMax, (int)s.caravans.size()); }
        std::printf("  đoàn buôn: có ở %d/20 năm, nhiều nhất %d | kẻ tự do %zu\n", seen, routesMax, s.rogues.size());
        const bool saved = s.disasters;
        s.disasters = false;
        for (int t = 0; t < DIS_COUNT; t++) frontier::cast(s, t, 40.f + 25 * t, 128.f, 10.f);
        for (int t = 0; t < ROGUE_COUNT; t++)
            for (const Civ& c : s.civs) if (c.alive && c.capital >= 0 && frontier::spawnRogue(s, t, c.capital % s.map.w + 0.5f, c.capital / s.map.w + 0.5f)) break;
        run(s, 3);
        CHECK(s.ag.size() > 40, "thiên tai/cướp xóa sổ thế giới");
        CHECK(frontier::plantForest(s, 128, 128, 12, 1.f) >= 0, "trồng rừng lỗi");
        std::printf("  đã thử %d thiên tai và %d loại kẻ tự do\n", (int)DIS_COUNT, (int)ROGUE_COUNT);
        s.disasters = saved;
    }
    std::printf("== Nhiệm vụ agent\n");
    int target = 0;
    for (const Civ& c : s.civs) if (c.alive && c.capital >= 0) { target = c.id; break; }
    uint32_t ids[MIS_COUNT];
    for (int t = 0; t < MIS_COUNT; t++) {
        std::string err;
        ids[t] = mission::spawn(s, t, t % RACE_COUNT, 40.f + 25 * t, 128.f, mission::needsCiv(t) ? target : 0, -1, "T", err);
        CHECK(ids[t] != 0, "không đặt được %s: %s", mission::name(t), err.c_str());
    }
    run(s, 40);
    for (const Mission& m : s.missions)
        std::printf("  %-22s tiến độ %3.0f%% %s, hy sinh %d\n", mission::name(m.type), m.progress * 100, m.done ? (m.failed ? "THẤT BẠI" : "xong") : "đang làm", m.deaths);

    std::printf("== Agent tự học (RL)\n");
    {
        AgentIntegration rl(std::filesystem::temp_directory_path() / "wb_test_exp");
        int placed = -1;
        for (int t = 0; t < s.map.count() && placed < 0; t += 37) {
            const Tile& tl = s.map.tiles[t];
            if (tl.height > 3 && tl.height < 40 && !tl.ownerCivId && s.map.bldAt[t] < 0 && !s.map.fire[t]) placed = t;
        }
        try {
            const auto id = rl.spawnExplorerAt(s, 0, placed % s.map.w + 0.5f, placed / s.map.w + 0.5f, "RL");
            for (int k = 0; k < 200; k++) { s.step(1.0f / s.cfg.ticksPerSecond); rl.update(s); }
            CHECK(rl.statusOf(id).has_value(), "mất agent RL");
            std::printf("  đặt được trên đất vô chủ\n");
        } catch (const std::exception& e) { CHECK(false, "RL: %s", e.what()); }
    }

    std::printf("== Lưu / tải\n");
    std::stringstream io(std::ios::in | std::ios::out | std::ios::binary);
    CHECK(writeSim(s, io), "không lưu được");
    auto other = std::make_unique<Sim>();
    other->knowledge.setConfig(s.knowledge.config());
    CHECK(readSim(*other, io), "không tải được");
    CHECK(other->ag.size() == s.ag.size() && other->missions.size() == s.missions.size(), "dữ liệu lệch sau khi tải");
    run(*other, 5);

    std::printf("== %s (%d lỗi)\n", fails ? "CÓ LỖI" : "ĐẠT", fails);
    return fails ? 1 : 0;
}
