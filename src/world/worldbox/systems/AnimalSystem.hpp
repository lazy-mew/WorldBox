#pragma once
// Hệ động vật: rải động vật hoang dã theo bioma, đi dạo, chạy trốn, săn mồi, sinh sản, già chết;
// gia súc (bò, cừu, lợn, gà, ngựa, dê) thuộc về vương quốc và cho lương thực.
#include "core/AnimalDefs.hpp"
#include "systems/Sim.hpp"

namespace wb {
namespace animalsys {

bool canStand(const Sim& s, const AnimalDef& d, float x, float y);
// Tạo 1 con tại (x, y). Trả về chỉ số, hoặc -1 nếu vị trí không hợp với môi trường sống của loài.
int  spawn(Sim& s, int kind, float x, float y, int civ = 0, float age = 0.f);
// Rải động vật hoang dã khi tạo thế giới mới.
void seedWild(Sim& s);
void update(Sim& s, float dt);
// Giết 1 con gần (x, y); trả về loài (>=0) hoặc -1. Gia súc có chủ sẽ cho lương thực.
int  butcherNear(Sim& s, float x, float y, float radius);
// Gán gia súc trong bán kính cho vương quốc; trả về số con.
int  herdTo(Sim& s, float x, float y, float radius, int civ);
int  count(const Sim& s, int kind);

}  // namespace animalsys
}  // namespace wb
