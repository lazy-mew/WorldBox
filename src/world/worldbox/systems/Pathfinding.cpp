#include "systems/Pathfinding.hpp"

#include <limits>
#include <queue>

namespace wb {

static const float kInf = std::numeric_limits<float>::infinity();

float tileCost(const Tile& t, PathMode mode) {
    if (mode == PM_SEA) return t.height < 0 ? 1.0f : 0.f;
    if (t.height < -5) return 0.f;                    // nước sâu: bắt buộc thuyền
    if (t.height < 0) return 2.5f;                    // nước nông: lội chậm
    float c = 1.0f;
    switch (t.biome) {
        case B_JUNGLE: c = 1.5f; break;
        case B_DESERT: c = 1.2f; break;
        case B_TUNDRA: c = 1.3f; break;
        case B_VOLCANIC: c = 2.0f; break;
        case B_MOUNTAIN: c = 3.0f; break;
        default: break;
    }
    if (t.height > 70) c = std::max(c, 3.0f);
    if (t.resource == R_WOOD) c += 0.6f;              // cây cối làm chậm
    return c;
}

float tileSpeed(const Tile& t) {
    if (t.height < 0) return 0.6f;
    float s = 1.0f;
    switch (t.biome) {
        case B_JUNGLE: s = 0.85f; break;
        case B_DESERT: s = 0.95f; break;
        case B_TUNDRA: s = 0.9f; break;
        case B_VOLCANIC: s = 0.9f; break;
        case B_MOUNTAIN: s = 0.5f; break;
        default: break;
    }
    if (t.height > 70) s = std::min(s, 0.5f);         // leo núi -50%
    return s;
}

namespace {
struct Node {
    float f;
    int i;
    bool operator<(const Node& o) const { return f > o.f; }
};
const int DX[8] = {1, -1, 0, 0, 1, 1, -1, -1};
const int DY[8] = {0, 0, 1, -1, 1, -1, 1, -1};
}  // namespace

bool PathService::astar(const WorldMap& m, int start, int goal, PathMode mode, float hw, int cap, std::vector<int32_t>& out) {
    out.clear();
    if (start == goal) return true;
    const int w = m.w, n = m.w * m.h;
    if ((int)g.size() != n) {
        g.assign(n, 0.f); parent.assign(n, -1); stamp.assign(n, 0); closed.assign(n, 0); cur = 0;
    }
    if (++cur == 0) {
        std::fill(stamp.begin(), stamp.end(), 0); std::fill(closed.begin(), closed.end(), 0); cur = 1;
    }
    const int gx = goal % w, gy = goal / w;
    auto H = [&](int i) {
        int dx = std::abs(i % w - gx), dy = std::abs(i / w - gy);
        return (float)std::max(dx, dy) + 0.41421356f * (float)std::min(dx, dy);
    };
    auto cost = [&](int i) -> float {
        if (i == goal || i == start) return 1.0f;
        return tileCost(m.tiles[i], mode);
    };

    std::priority_queue<Node> open;
    g[start] = 0; parent[start] = -1; stamp[start] = cur;
    open.push({hw * H(start), start});
    int best = start;
    float bestH = H(start);
    int expanded = 0;
    bool found = false;

    while (!open.empty()) {
        Node nd = open.top(); open.pop();
        int c = nd.i;
        if (closed[c] == cur) continue;
        closed[c] = cur;
        if (c == goal) { found = true; best = c; break; }
        if (++expanded > cap || budget <= 0) break;
        --budget;
        float hc = H(c);
        if (hc < bestH) { bestH = hc; best = c; }
        const int cx = c % w, cy = c / w;
        for (int d = 0; d < 8; d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || ny < 0 || nx >= w || ny >= m.h) continue;
            int ni = ny * w + nx;
            if (closed[ni] == cur) continue;
            float tc = cost(ni);
            if (tc <= 0) continue;
            float step = tc;
            if (d >= 4) {  // đi chéo: không cắt góc
                if (cost(cy * w + nx) <= 0 || cost(ny * w + cx) <= 0) continue;
                step *= 1.41421356f;
            }
            float ng = g[c] + step;
            if (stamp[ni] != cur || ng < g[ni]) {
                stamp[ni] = cur; g[ni] = ng; parent[ni] = c;
                open.push({ng + hw * H(ni), ni});
            }
        }
    }
    totalExpanded += expanded;
    if (!found && best == start) return false;
    for (int c = best; c != start && c >= 0; c = parent[c]) out.push_back(c);
    return found;
}

// --------------------------------------------------------------------- Flow field
void FlowField::build(const WorldMap& m, int tgt, PathMode md) {
    target = tgt; mode = md; w = m.w; h = m.h;
    cost.assign((size_t)w * h, kInf);
    struct QN { float c; int i; bool operator<(const QN& o) const { return c > o.c; } };
    std::priority_queue<QN> q;
    cost[tgt] = 0; q.push({0, tgt});
    while (!q.empty()) {
        QN n = q.top(); q.pop();
        if (n.c > cost[n.i]) continue;
        int cx = n.i % w, cy = n.i / w;
        for (int d = 0; d < 8; d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
            int ni = ny * w + nx;
            float tc = tileCost(m.tiles[ni], mode);
            if (tc <= 0) continue;
            float step = tc * (d >= 4 ? 1.41421356f : 1.0f);
            float nc = n.c + step;
            if (nc < cost[ni]) { cost[ni] = nc; q.push({nc, ni}); }
        }
    }
}

int FlowField::next(const WorldMap& m, int tile) const {
    if (tile < 0 || tile >= (int)cost.size()) return -1;
    float cur = cost[tile];
    if (cur == kInf && tile != target) return -1;
    int cx = tile % w, cy = tile / w, best = -1;
    float bc = cur;
    for (int d = 0; d < 8; d++) {
        int nx = cx + DX[d], ny = cy + DY[d];
        if (nx < 0 || ny < 0 || nx >= w || ny >= h) continue;
        int ni = ny * w + nx;
        if (cost[ni] >= bc) continue;
        if (d >= 4) {
            if (cost[cy * w + nx] == kInf || cost[ny * w + cx] == kInf) continue;
        }
        bc = cost[ni]; best = ni;
    }
    return best;
}

}  // namespace wb
