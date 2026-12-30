// Công cụ chạy mô phỏng không cần đồ họa: kiểm thử logic + đo hiệu năng.
//   worldbox_sim --seed 1 --years 300 --size 256
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>

#include "systems/AgentAI.hpp"
#include "systems/GodPowers.hpp"
#include "systems/SaveLoad.hpp"
#include "core/Config.hpp"
#include "systems/Sim.hpp"

using namespace wb;

int main(int argc, char** argv) {
    uint64_t seed = 1; int years = 200, size = 256; bool hist = false, selftest = false;
    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) seed = std::strtoull(argv[++i], 0, 10);
        else if (!std::strcmp(argv[i], "--years") && i + 1 < argc) years = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) size = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--history")) hist = true;
        else if (!std::strcmp(argv[i], "--selftest")) selftest = true;
        else if (!std::strcmp(argv[i], "--dump-config") && i + 1 < argc) { Config::defaults().saveFile(argv[++i]); return 0; }
    }
    auto sim = std::make_unique<Sim>();
    sim->newWorld(seed, size, true);
    const float dt = 1.0f / sim->cfg.ticksPerSecond;
    if (selftest) {   // thử toàn bộ quyền năng của Chúa + lưu/tải
        for (int i = 0; i < dt * 0 + 20 * 40; i++) sim->step(dt);
        ToolState ts;
        Rng r(9);
        for (int round = 0; round < 3; round++) {
            for (int t = TOOL_RAISE; t < TOOL_COUNT; t++) {
                ts.tool = (Tool)t; ts.brush = 1 + r.range(0, 8); ts.race = r.range(0, 4); ts.biome = r.range(0, B_COUNT);
                for (int k = 0; k < 6; k++) {
                    float x = r.rf(5, sim->map.w - 5), y = r.rf(5, sim->map.h - 5);
                    if (k < 2 && !sim->civs.empty() && sim->civs[0].capital >= 0) { x = sim->civs[0].capital % sim->map.w; y = sim->civs[0].capital / sim->map.w; }
                    god::apply(*sim, ts, x, y, true, 0.1f);
                    for (int s2 = 0; s2 < 40; s2++) sim->step(dt);
                }
            }
        }
        std::printf("Sau quyền năng: dân %d, vương quốc %d\n", sim->totalPop(), sim->aliveCivs());
        const auto savePath = std::filesystem::temp_directory_path() /
                              ("worldbox_selftest_" +
                               std::to_string(std::chrono::high_resolution_clock::now()
                                                  .time_since_epoch().count()) +
                               ".wbs");
        auto cleanupSave = [&]() {
            std::error_code cleanupError;
            std::filesystem::remove(savePath, cleanupError);
            if (cleanupError) {
                std::fprintf(stderr, "Không xóa được file selftest tạm: %s\n",
                             cleanupError.message().c_str());
            }
        };
        if (!saveGame(*sim, savePath.string())) {
            cleanupSave();
            std::printf("LƯU LỖI\n");
            return 2;
        }
        int pop = sim->totalPop(), y0 = sim->year();
        auto sim2 = std::make_unique<Sim>();
        if (!loadGame(*sim2, savePath.string())) {
            cleanupSave();
            std::printf("TẢI LỖI\n");
            return 3;
        }
        std::printf("Tải lại: dân %d (gốc %d), năm %d (gốc %d)\n", sim2->totalPop(), pop, sim2->year(), y0);
        for (int i = 0; i < 20 * 120; i++) sim2->step(dt);
        std::printf("Chạy tiếp sau tải: dân %d, năm %d, vương quốc %d. OK\n", sim2->totalPop(), sim2->year(), sim2->aliveCivs());
        cleanupSave();
        return 0;
    }
    auto t0 = std::chrono::steady_clock::now();
    int nextReport = 0;
    while (sim->year() < years) {
        sim->step(dt);
        if (sim->year() >= nextReport) {
            nextReport += 25;
            std::printf("== Năm %d: dân %d, vương quốc %d, expanded A* %lld\n", sim->year(), sim->totalPop(), sim->aliveCivs(), sim->paths.totalExpanded);
            for (const Civ& c : sim->civs) {
                if (!c.alive) continue;
                std::printf("   %-34s pop %3d lính %2d era %d equip %d gov %d food %5.0f stab %3.0f gỗ %3.0f đá %3.0f sắt %3.0f vàng %3.0f nc %.0f/%.1f\n",
                            sim->civName(c.id).c_str(), c.pop, c.soldiers, c.era, c.equipTier, c.gov, c.food, c.stability,
                            c.stock[R_WOOD], c.stock[R_STONE], c.stock[R_IRON], c.stock[R_GOLD], c.research, c.researchRate);
            }
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("Chạy %d năm (%d tick) trong %.2fs => %.0f tick/s, dân %d\n", years, sim->tickCount, secs, sim->tickCount / secs, sim->totalPop());
    if (hist) for (const auto& h : sim->history) std::printf("[Năm %d] %s\n", h.year, h.text.c_str());
    return 0;
}
