#pragma once
#include "systems/Sim.hpp"

namespace wb {
namespace buildsys {

bool canAfford(const Civ& c, const BuildingDef& d);
bool canBuildAt(const Sim& s, const Civ& c, int type, int tile);
int  findSite(Sim& s, const Civ& c, int type, int centerTile = -1);
bool isMilitaryBuilding(const Config& config, int type);
int  buildingCapacity(const BuildingDef& definition);
int  occupiedCount(const Sim& s, int bi);
float storageCapacity(const Building& b);
float storageUsed(const Building& b);
bool  addToStorage(Sim& s, int bi, int resource, float amount);
// Đặt công trình (công trường). instant = hoàn thành ngay, miễn phí (Trung tâm khởi đầu).
int  place(Sim& s, int civ, int type, int tile, bool instant);
void complete(Sim& s, int bi);
void destroy(Sim& s, int bi, int byCiv);
int  housingOf(const Sim& s, const Civ& c, int type);

void recount(Sim& s);              // dựng lại cache/civ stats từ danh sách công trình (mỗi giây)
void claimBuilding(Sim& s, int bi);
void recomputeTerritory(Sim& s);   // lãnh thổ + độ ma sát biên giới
void plan(Sim& s, Civ& c);         // AI quy hoạch: chọn công trình tiếp theo
void updateDefenses(Sim& s, float dt);   // tháp canh bắn, đền thờ hồi máu

}  // namespace buildsys
}  // namespace wb
