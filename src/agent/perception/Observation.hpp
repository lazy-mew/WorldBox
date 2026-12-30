#pragma once
// Bố cục vector quan sát của agent-RL (tổng 496 số). Mọi chỉ số đã chuẩn hoá về [0,1] hoặc [-1,1].
//   A. Vô hướng cơ bản      [  0.. 31]  máu, vị trí, vương quốc, nhiệm vụ, tộc, khả năng, túi đồ
//   B. Hướng tới mục tiêu   [ 32.. 63]  8 mục tiêu x (có?, dx, dy, khoảng cách)
//   C. Môi trường           [ 64.. 79]  động vật, dòng hải lưu, thời gian, lãnh thổ, địa hình dưới chân
//   D. Ngoại giao           [ 80.. 87]  quan hệ với nước mục tiêu, chiến tranh, đồng minh, ổn định, lương thực
//   E. Trạng thái nội tại   [ 88..103]  FSM, vận tốc, tuổi, buff, vai trò
//   F. Lưới địa hình 7x7    [104..495]  mỗi ô 8 kênh (xem PatchChannel), bước 2 ô => nhìn xa +-6 ô
#include <array>
#include <cstddef>

namespace worldbox::agent {

constexpr int PatchRadius = 3;
constexpr int PatchStride = 2;
constexpr int PatchSide = 2 * PatchRadius + 1;
constexpr int PatchCells = PatchSide * PatchSide;
constexpr int PatchChannels = 8;

enum PatchChannel : int {
    PatchBlocked = 0,   // 1: không đi bộ được (nước sâu, núi cao, ngoài bản đồ)
    PatchMoveCost,      // chi phí đi lại 0..1
    PatchElevation,     // độ cao so với ô agent, -1..1
    PatchResource,      // có tài nguyên khai thác được
    PatchOwnership,     // +1 của mình, +0.5 đồng minh, -0.5 nước khác, -1 đang chiến tranh, 0 vô chủ
    PatchBuilding,      // 0 không, 0.5 công trình nước khác, 1 công trình của mình
    PatchHazard,        // 1 lửa, 0.6 bão, 0.8 thiên thạch
    PatchExplored       // đã đi qua
};

constexpr std::size_t ScalarFeatures = 32;
constexpr std::size_t TargetCount = 8;
constexpr std::size_t TargetFeatures = TargetCount * 4;
constexpr std::size_t EnvFeatures = 16;
constexpr std::size_t DiplomacyFeatures = 8;
constexpr std::size_t InternalFeatures = 16;
constexpr std::size_t PatchFeatures = static_cast<std::size_t>(PatchCells) * PatchChannels;

constexpr std::size_t TargetOffset = ScalarFeatures;
constexpr std::size_t EnvOffset = TargetOffset + TargetFeatures;
constexpr std::size_t DiplomacyOffset = EnvOffset + EnvFeatures;
constexpr std::size_t InternalOffset = DiplomacyOffset + DiplomacyFeatures;
constexpr std::size_t PatchOffset = InternalOffset + InternalFeatures;
constexpr std::size_t ObservationSize = PatchOffset + PatchFeatures;

enum TargetKind : std::size_t {
    TargetResource = 0, TargetEnemy, TargetBuildSite, TargetThreatAnimal,
    TargetPreyAnimal, TargetOwnCapital, TargetEnemyCapital, TargetHazard
};

struct Observation {
    std::array<float, ObservationSize> features{};
};

} // namespace worldbox::agent
