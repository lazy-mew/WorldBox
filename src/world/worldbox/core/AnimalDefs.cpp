#include "core/AnimalDefs.hpp"

#include <algorithm>

namespace wb {
namespace {
constexpr uint8_t P = 1 << B_PLAINS, V = 1 << B_VOLCANIC, D = 1 << B_DESERT, J = 1 << B_JUNGLE,
                  T = 1 << B_TUNDRA, M = 1 << B_MOUNTAIN, W = 1 << B_WATER;
using H = Habitat; using Dt = Diet;
//                key         name               spr habitat  diet               dom    spd  hp    size  biomes     w     life
const AnimalDef kDefs[kAnimalKinds] = {
    {"wolf",      "Sói",              0, H::Land,  Dt::Carnivore, false, 1.5f, 30, 1.05f, P | T | M,        1.0f, 700},
    {"bear",      "Gấu",              1, H::Land,  Dt::Carnivore, false, 1.0f, 60, 1.30f, P | J | M,        0.6f, 900},
    {"deer",      "Hươu",             2, H::Land,  Dt::Herbivore, false, 1.8f, 24, 1.25f, P | J,            1.6f, 600},
    {"fox",       "Cáo",              3, H::Land,  Dt::Carnivore, false, 1.6f, 16, 0.90f, P | T,            0.9f, 500},
    {"boar",      "Lợn rừng",         4, H::Land,  Dt::Herbivore, false, 1.3f, 32, 1.05f, P | J,            1.2f, 600},
    {"rabbit",    "Thỏ",              5, H::Land,  Dt::Herbivore, false, 2.0f, 8,  0.75f, P | T | D,        2.2f, 300},
    {"cow",       "Bò",               6, H::Land,  Dt::Herbivore, true,  0.7f, 40, 1.30f, P,                0.0f, 900},
    {"sheep",     "Cừu",              7, H::Land,  Dt::Herbivore, true,  0.7f, 22, 1.00f, P,                0.0f, 700},
    {"pig",       "Lợn",              8, H::Land,  Dt::Herbivore, true,  0.7f, 28, 1.00f, P,                0.0f, 700},
    {"chicken",   "Gà",               9, H::Land,  Dt::Herbivore, true,  0.9f, 6,  0.70f, P,                0.0f, 400},
    {"horse",    "Ngựa",             10, H::Land,  Dt::Herbivore, true,  1.6f, 40, 1.35f, P,                0.0f, 900},
    {"goat",      "Dê",              11, H::Land,  Dt::Herbivore, true,  1.1f, 22, 1.00f, P | M,            0.0f, 700},
    {"polarbear", "Gấu trắng",       12, H::Land,  Dt::Carnivore, false, 1.0f, 70, 1.35f, T,                0.7f, 900},
    {"camel",     "Lạc đà",          13, H::Land,  Dt::Herbivore, false, 0.9f, 45, 1.40f, D,                1.2f, 800},
    {"salamander","Kỳ nhông lửa",    14, H::Land,  Dt::Carnivore, false, 0.8f, 20, 1.00f, V,                1.0f, 700},
    {"tiger",     "Hổ",              15, H::Land,  Dt::Carnivore, false, 1.5f, 50, 1.25f, J,                0.7f, 800},
    {"monkey",    "Khỉ",             16, H::Land,  Dt::Herbivore, false, 1.4f, 14, 0.85f, J,                1.4f, 500},
    {"eagle",     "Đại bàng",        17, H::Air,   Dt::Carnivore, false, 2.2f, 14, 1.30f, M | T,            0.6f, 600},
    {"fish",      "Cá",              18, H::Water, Dt::Herbivore, false, 1.2f, 6,  0.80f, W,                4.0f, 300},
    {"shark",     "Cá mập",          19, H::Water, Dt::Carnivore, false, 1.6f, 55, 1.40f, W,                0.5f, 900},
    {"crab",      "Cua",             20, H::Shore, Dt::Herbivore, false, 0.6f, 8,  0.75f, W | P | D,        1.5f, 400},
    {"penguin",   "Chim cánh cụt",   21, H::Land,  Dt::Herbivore, false, 0.7f, 18, 0.95f, T,                1.5f, 600},
    {"snake",     "Rắn",             22, H::Land,  Dt::Carnivore, false, 0.9f, 10, 0.90f, D | J,            1.0f, 500},
    {"rat",       "Chuột",           23, H::Land,  Dt::Herbivore, false, 1.4f, 5,  0.60f, P | D | J | V,    1.0f, 250},
};
}  // namespace

const AnimalDef& animalDef(int kind) { return kDefs[std::clamp(kind, 0, kAnimalKinds - 1)]; }

}  // namespace wb
