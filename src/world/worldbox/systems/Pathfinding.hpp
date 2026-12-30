#pragma once
// A* (nhóm nhỏ) và Flow Field (quân đội lớn). Trọng số theo địa hình:
// đồng bằng = 1, rừng = 1.5, núi (h > 70) = 3, nước sâu = vô cực (cần thuyền).
#include "core/WorldMap.hpp"

namespace wb {

enum PathMode : uint8_t { PM_LAND = 0, PM_SEA = 1 };

// <= 0: không đi được
float tileCost(const Tile& t, PathMode mode);
// Hệ số tốc độ di chuyển theo địa hình (1 = 100%)
float tileSpeed(const Tile& t);

struct PathService {
    std::vector<float> g;
    std::vector<int32_t> parent;
    std::vector<uint32_t> stamp, closed;
    uint32_t cur = 0;
    int budget = 0;          // số node được phép mở rộng trong tick này
    long long totalExpanded = 0;

    // hw: trọng số heuristic (1 = tối ưu, >1 = tham lam, nhanh hơn nhưng kém tối ưu - dành cho lãnh đạo kém thông minh)
    // cap: số node tối đa. Nếu chạm cap trả về đường đến node gần đích nhất.
    // out: đảo ngược (back() = bước kế tiếp), không gồm ô xuất phát.
    bool astar(const WorldMap& m, int start, int goal, PathMode mode, float hw, int cap, std::vector<int32_t>& out);
};

struct FlowField {
    int target = -1;
    int w = 0, h = 0;
    PathMode mode = PM_LAND;
    double builtAt = -1e9;
    std::vector<float> cost;   // chi phí còn lại tới đích (Dijkstra)

    void build(const WorldMap& m, int target, PathMode mode);
    // ô láng giềng có chi phí thấp nhất, -1 nếu bí
    int next(const WorldMap& m, int tile) const;
};

}  // namespace wb
