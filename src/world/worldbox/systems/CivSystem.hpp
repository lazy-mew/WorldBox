#pragma once
#include "systems/Sim.hpp"

namespace wb {
namespace civsys {

void update(Sim& s, float dt);   // kinh tế, nghiên cứu, chính trị, ngoại giao, chiến tranh, giao thương
// Lập vương quốc mới (không tạo Trung tâm); trả về id (0 nếu hết chỗ)
int  createCiv(Sim& s, int race, int tile);
void collapse(Sim& s, Civ& c, const char* why);
std::string genName(Rng& rng, int race);
// Quan hệ giữa hai vương quốc (dùng cho AI và cho quyền năng của Chúa)
void declareWar(Sim& s, int a, int b);
void makePeace(Sim& s, int a, int b);
// Một ngôi làng/thành phố quanh centerTile ly khai khỏi vương quốc civId; trả về id vương quốc mới (0 nếu thất bại).
int  secede(Sim& s, int civId, int centerTile, float radius, bool takeCapital);
// Lập vương quốc ngay tại một vị trí với các cư dân cho trước (dùng khi bắt đầu/God tool)
int  foundAt(Sim& s, int race, int tile, const std::vector<int>& members);
void gatherIntel(Sim& s, int observer, int target);

}  // namespace civsys
}  // namespace wb
