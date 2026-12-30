#pragma once
// Agent theo nhiệm vụ: đặt ở bất kỳ ô đất nào, tự đi đường và làm việc được giao.
#include <cstdint>
#include <string>

namespace wb {
struct Sim;

enum MissionType : uint8_t { MIS_EXPLORE, MIS_SURVIVE, MIS_GATHER, MIS_SETTLE, MIS_TEACH, MIS_KING, MIS_DESTROY, MIS_COUNT };
constexpr uint32_t kMissionIdBase = 0x40000000u;   // controllerId >= mốc này thuộc hệ nhiệm vụ, không phải RL

struct Mission {
    uint32_t id = 0;
    uint8_t type = MIS_EXPLORE, race = 0, targetCiv = 0, done = 0, failed = 0;
    int32_t targetTile = -1, spawnTile = -1;
    float progress = 0, goal = 0, timer = 0;
    int32_t deaths = 0;
};

namespace mission {
const char* name(int type);
const char* help(int type);
bool needsCiv(int type);
// targetTile < 0: tự chọn. Trả về 0 và ghi lỗi nếu không đặt được.
uint32_t spawn(Sim& s, int type, int race, float x, float y, int targetCiv, int targetTile,
               const std::string& agentName, std::string& error);
void update(Sim& s, float dt);
int indexOf(const Sim& s, uint32_t id);   // chỉ số cư dân đang mang nhiệm vụ, -1 nếu không có
void remove(Sim& s, uint32_t id);
}  // namespace mission
}  // namespace wb
