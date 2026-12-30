#pragma once
// Bảng loài động vật (dữ liệu thuần, không phụ thuộc đồ hoạ). Thêm loài mới = thêm 1 dòng trong AnimalDefs.cpp.
#include <cstdint>

#include "core/Types.hpp"

namespace wb {

enum class Habitat : uint8_t { Land, Water, Shore, Air };
enum class Diet : uint8_t { Herbivore, Carnivore };

struct AnimalDef {
    const char* key;
    const char* name;        // tên hiển thị tiếng Việt
    uint8_t sprite;          // ô trong animals.png (6 cột x 4 hàng)
    Habitat habitat;
    Diet diet;
    bool domestic;           // gia súc: thuộc về vương quốc, cho lương thực
    float speed;             // ô/giây khi đi dạo
    float maxHp;
    float size;              // kích thước vẽ (ô)
    uint8_t biomeMask;       // bit theo Biome: nơi sinh sống tự nhiên
    float weight;            // trọng số khi rải động vật hoang dã
    float lifespan;          // giây (đơn vị thời gian game thực)
};

constexpr int kAnimalKinds = 24;
const AnimalDef& animalDef(int kind);
inline uint8_t biomeBit(int b) { return (uint8_t)(1u << b); }

}  // namespace wb
