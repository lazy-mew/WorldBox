#pragma once
// Dữ liệu cho địa hình mở rộng, thiên tai, người không lập quốc, đạn và kinh tế.
#include <cstdint>
#include <vector>

namespace wb {

enum Feature : uint8_t { FEAT_NONE, FEAT_RIVER, FEAT_BRIDGE, FEAT_SWAMP, FEAT_HILL, FEAT_SACRED, FEAT_CORRUPT, FEAT_RUIN, FEAT_RUIN_USED, FEAT_CAVE };
enum Disaster : uint8_t { DIS_RAIN, DIS_DROUGHT, DIS_QUAKE, DIS_FLOOD, DIS_VOLCANO, DIS_TSUNAMI, DIS_PLAGUE, DIS_COUNT };
enum RogueType : uint8_t { ROGUE_BANDIT, ROGUE_FIRE, ROGUE_ICE, ROGUE_STORM, ROGUE_COUNT };
enum ShotKind : uint8_t { SHOT_FIRE, SHOT_ICE, SHOT_STORM, SHOT_BOMB, SHOT_ARROW, SHOT_LAVA };
enum Good : uint8_t { GOOD_FOOD, GOOD_WOOD, GOOD_STONE, GOOD_IRON, GOOD_COUNT };

struct Zone { float x = 0, y = 0, r = 10, ttl = 10, age = 0; uint8_t type = DIS_RAIN; };
struct Rogue {
    float x = 0, y = 0, hp = 100, mana = 100, cool = 0, think = 0, homeX = 0, homeY = 0, tx = 0, ty = 0, loot = 0, hiredFor = 0;
    uint8_t type = ROGUE_BANDIT, hiredBy = 0;
};
struct Shot { float x = 0, y = 0, tx = 0, ty = 0, t = 0, dur = 1; uint8_t kind = SHOT_ARROW, friendCiv = 0; };
struct PriceSample { float p[GOOD_COUNT] = {1, 1, 1, 1}; };

struct MarchRoute {
    uint8_t fromCiv = 0, toCiv = 0;
    int fromTile = -1, toTile = -1;     // điểm tập trung -> mục tiêu
    std::vector<int32_t> path;          // đường đi (A* hoặc flow field)
    float progress = 0.f;               // 0..1 để chạy hiệu ứng mũi tên
    bool active = true;
};

}  // namespace wb
