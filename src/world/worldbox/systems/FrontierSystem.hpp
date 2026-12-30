#pragma once
#include <string>
#include "systems/FrontierData.hpp"

namespace wb {
struct Sim;
namespace frontier {
void generate(Sim& s);                    // rải sông, đầm lầy, đồi, rừng thiêng, đất nhiễm phép, phế tích, hang
void update(Sim& s, float dt);
void cast(Sim& s, int disaster, float x, float y, float radius);
bool spawnRogue(Sim& s, int type, float x, float y);
int plantForest(Sim& s, float x, float y, int radius, float density);
float speedFactor(const Sim& s, int tile);
float defenseBonus(const Sim& s, int tile);
float price(const Sim& s, int civId, int good);
int season(const Sim& s);                 // 0 xuân, 1 hạ, 2 thu, 3 đông (mỗi mùa một năm)
const char* seasonName(int season);
const char* goodName(int good);
const char* disasterName(int type);
const char* rogueName(int type);
const char* featureName(int feature);
}  // namespace frontier
}  // namespace wb
