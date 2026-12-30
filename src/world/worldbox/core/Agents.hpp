#pragma once
// Data-Oriented Design: mỗi thuộc tính của cư dân nằm trong một mảng riêng (SoA).
#include "core/Types.hpp"
#include <string>

namespace wb {

enum AState : uint8_t {
    S_IDLE = 0,   // đi lang thang / quyết định việc tiếp theo
    S_GATHER,     // tìm & khai thác tài nguyên
    S_RETURN,     // mang đồ về kho
    S_BUILD,      // dựng công trình
    S_FIGHT,      // phòng thủ / tấn công
    S_REPRODUCE,  // về nhà sinh con
    S_WORK,       // nhà nghiên cứu làm việc tại viện
    S_FLEE,       // chạy trốn kẻ địch
    S_HUNT,       // săn động vật
    S_ENTER,      // đang đi vào công trình
    S_INSIDE,     // đang ở bên trong công trình
    S_STATE_COUNT
};

enum ARole : uint8_t { ROLE_WORKER = 0, ROLE_SOLDIER, ROLE_SCHOLAR, ROLE_COUNT };
enum SoldierClass : uint8_t {
    UNIT_NONE = 0, UNIT_INFANTRY, UNIT_ROYAL_GUARD, UNIT_ARCHER, UNIT_CAVALRY, UNIT_CLASS_COUNT
};
enum WeaponType : uint8_t {
    WEAPON_NONE = 0, WEAPON_LONGSWORD, WEAPON_BOW, WEAPON_CANNON, WEAPON_SHIELD, WEAPON_ARMOR, WEAPON_COUNT
};

enum AFlag : uint8_t { F_NEEDPATH = 1, F_DEAD = 2, F_ADULT = 4, F_RL_CONTROLLED = 8 };

constexpr float kAdultAge = 16.0f;
constexpr float kReproductiveStartAge = 18.0f;
constexpr float kReproductiveEndAge = 48.0f;

struct Agents {
    std::vector<float> x, y;             // toạ độ theo ô (số thực), ô = (int)x,(int)y
    std::vector<float> hp, age, think, carry, buff, cool, work, timer;
    std::vector<uint8_t> race, civ, state, role, carryRes, flags;
    std::vector<uint8_t> soldierClass, soldierTier, weaponType, armorTier;
    std::vector<uint32_t> controllerId;  // 0: cư dân thường, khác 0: AgentSystem ID
    std::vector<std::string> customName; // tên do chúa đặt cho agent-RL
    std::vector<int32_t> target, home, goal;   // goal: ô đích đang đi tới (-1: không có)
    std::vector<std::vector<int32_t>> path;   // đường đi (đảo ngược: back() là bước kế tiếp)
    std::vector<uint8_t> visitedCiv;

    size_t size() const { return x.size(); }

    template <class F> void each(F&& f) {
        eachCore(f);
        f(soldierClass); f(soldierTier); f(weaponType); f(armorTier); f(visitedCiv);
    }
    template <class F> void each(F&& f) const {
        eachCore(f);
        f(soldierClass); f(soldierTier); f(weaponType); f(armorTier); f(visitedCiv);
    }
    template <class F> void eachCore(F&& f) {
        f(x); f(y); f(hp); f(age); f(think); f(carry); f(buff); f(cool); f(work); f(timer);
        f(race); f(civ); f(state); f(role); f(carryRes); f(flags); f(controllerId);
        f(target); f(home); f(goal); f(path); f(customName);
    }
    template <class F> void eachCore(F&& f) const {
        f(x); f(y); f(hp); f(age); f(think); f(carry); f(buff); f(cool); f(work); f(timer);
        f(race); f(civ); f(state); f(role); f(carryRes); f(flags); f(controllerId);
        f(target); f(home); f(goal); f(path); f(customName);
    }
    int add() {
        each([](auto& v) { v.emplace_back(); });
        return (int)size() - 1;
    }
    void removeSwap(int i) {
        each([&](auto& v) {
            if ((size_t)i != v.size() - 1) v[i] = std::move(v.back());
            v.pop_back();
        });
    }
    void clear() { each([](auto& v) { v.clear(); }); }
};

}  // namespace wb
