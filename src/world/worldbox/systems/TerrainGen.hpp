#pragma once
#include "systems/Sim.hpp"

namespace wb {
namespace terrain {

// Sinh bản đồ bằng 3 lớp FastNoiseLite (Height, Temperature, Moisture) + tài nguyên.
void generate(Sim& s, uint64_t seed, WorldLayout layout = WorldLayout::Greatland);
// Gọi sau khi chỉnh độ cao một ô: cập nhật biome / xoá công trình chìm dưới nước...
void refreshTile(Sim& s, int i);
// Đặt tài nguyên và độ bền khởi tạo cho ô
void placeResource(Tile& t, uint8_t res);
// Khai thác một đơn vị tài nguyên; trả về true khi ô đã cạn.
bool consumeResource(Tile& t);
// Thử rải tài nguyên ngẫu nhiên cho ô theo quy tắc biome/độ cao. densityMul scale xác suất.
uint8_t rollResource(Sim& s, int i, float densityMul, bool nearWater);
uint8_t resourceMaxHp(uint8_t res);

}  // namespace terrain
}  // namespace wb
