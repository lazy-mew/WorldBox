#pragma once
// Các kiểu dữ liệu cơ bản dùng chung toàn dự án (không phụ thuộc SFML).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace wb {

// ---- Địa hình (khớp comment trong Tile của bản kế hoạch) -------------------
enum Biome : uint8_t {
    B_WATER = 0, B_PLAINS, B_VOLCANIC, B_DESERT, B_JUNGLE, B_TUNDRA, B_MOUNTAIN, B_COUNT
};

enum class WorldLayout : uint8_t {
    Greatland = 0, CircularIsland, FourContinents, Archipelago, Ring, TwinContinents, Count
};

// ---- Tài nguyên: 0 Trống, 1 Gỗ, 2 Đá, 3 Vàng, 4 Sắt, 5 Kim cương, 6 Đá quý, 7 Titanium
enum Res : uint8_t {
    R_NONE = 0, R_WOOD, R_STONE, R_GOLD, R_IRON, R_DIAMOND, R_GEMS, R_TITANIUM,
    R_MEAT, R_MILK, R_BONES, R_METAL, R_SAND, R_WHEAT, R_COUNT
};

enum Race : uint8_t { RACE_HUMAN = 0, RACE_ELF, RACE_ORC, RACE_DWARF, RACE_COUNT };

// Bốn chế độ nền văn minh
enum Gov : uint8_t {
    GOV_TRIBAL = 0,   // Thần quyền / Bộ lạc
    GOV_FEUDAL,       // Phong kiến
    GOV_MONARCHY,     // Quân chủ lập hiến
    GOV_REPUBLIC,     // Cộng hòa
    GOV_COUNT
};

enum Bld : uint8_t {
    BLD_NONE = 0,
    // chung
    BLD_TOWNHALL, BLD_HOUSE, BLD_STORAGE, BLD_FARM, BLD_RESEARCH, BLD_WORKSHOP, BLD_MARKET, BLD_GARRISON,
    // Phong kiến
    BLD_CASTLE, BLD_WATCHTOWER, BLD_BARRACKS, BLD_TERRACE,
    // Quân chủ lập hiến
    BLD_PARLIAMENT, BLD_GRANDMARKET, BLD_SCHOOL, BLD_HARBOR,
    // Cộng hòa
    BLD_PLAZA, BLD_ACADEMY, BLD_FOUNDRY,
    // Thần quyền / Bộ lạc
    BLD_TEMPLE, BLD_MONOLITH, BLD_RITUALTENT,
    // Quân sự mở rộng
    BLD_ARCHERY_RANGE, BLD_STABLE, BLD_NAVAL_ACADEMY, BLD_SHIPYARD,
    BLD_COUNT
};

constexpr int kEraCount = 6;       // Gỗ, Đá, Sắt, Vàng, Kim cương, Titanium
constexpr int kMaxCivs = 255;

// Đúng 6 byte/ô như bản kế hoạch: bản đồ 512x512 ~ 1.5MB.
struct Tile {
    int8_t  height = 0;       // -20 (vực sâu) .. 100 (đỉnh núi)
    uint8_t biome = B_PLAINS;
    uint8_t resource = R_NONE;
    uint8_t resourceHp = 0;   // độ bền tài nguyên còn lại
    uint8_t ownerCivId = 0;   // 0 vô chủ, 1..255 vương quốc
    uint8_t buildingId = 0;   // loại công trình đã hoàn thành trên ô
};
static_assert(sizeof(Tile) == 6, "Tile phải đúng 6 byte");

struct RGB {
    uint8_t r = 255, g = 255, b = 255;
};

// ---- RNG xorshift64* nhanh, xác định theo seed -----------------------------
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 88172645463325252ULL) {
        s = seed ? seed : 1;
        for (int i = 0; i < 6; i++) next();
    }
    uint32_t next() {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return (uint32_t)((s * 2685821657736338717ULL) >> 32);
    }
    float f() { return (next() >> 8) * (1.0f / 16777216.0f); }           // [0,1)
    int range(int lo, int hi) { return hi <= lo ? lo : lo + (int)(next() % (uint32_t)(hi - lo)); }  // [lo,hi)
    bool chance(float p) { return f() < p; }
    float rf(float lo, float hi) { return lo + (hi - lo) * f(); }
};

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace wb
