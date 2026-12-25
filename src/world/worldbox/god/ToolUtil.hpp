#pragma once
// Tiện ích dùng chung cho các công cụ của Chúa.
#include <cmath>
#include <functional>

#include "god/GodTool.hpp"

namespace wb {
namespace godutil {

// Gọi f(chỉ số ô, khoảng cách chuẩn hoá 0..1) cho mọi ô trong cọ tròn bán kính `radius`.
inline void forBrush(Sim& s, float wx, float wy, int radius, const std::function<void(int, float)>& f) {
    const int cx = (int)wx, cy = (int)wy;
    for (int y = cy - radius; y <= cy + radius; y++)
        for (int x = cx - radius; x <= cx + radius; x++) {
            if (!s.map.in(x, y)) continue;
            const float d = std::sqrt((float)((x - cx) * (x - cx) + (y - cy) * (y - cy)));
            if (d <= radius + 0.3f) f(s.map.idx(x, y), d / std::max(1, radius));
        }
}

// Vương quốc ở vị trí (wx, wy): chủ lãnh thổ, hoặc vương quốc có công trình gần nhất trong 12 ô. 0 nếu không có.
inline int civAt(const Sim& s, float wx, float wy) {
    if (!s.inMap(wx, wy)) return 0;
    const int owner = s.map.tiles[s.tileOf(wx, wy)].ownerCivId;
    if (owner > 0) return owner;
    float bd = 12.f * 12.f; int found = 0;
    for (const Building& b : s.blds) {
        if (!b.alive) continue;
        const float dx = (b.tile % s.map.w + 0.5f) - wx, dy = (b.tile / s.map.w + 0.5f) - wy;
        if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; found = b.civ; }
    }
    return found;
}

// Bộ hẹn giờ cho công cụ cọ: chỉ tác động mỗi ~0.06s khi giữ chuột (hoặc ngay lúc bấm).
struct BrushPulse {
    float acc = 0;
    bool fire(const ToolContext& c, float period = 0.06f) {
        acc += c.dt;
        if (acc >= period || c.click) { acc = 0; return true; }
        return false;
    }
};

}  // namespace godutil
}  // namespace wb
