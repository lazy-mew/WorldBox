#pragma once
// Lưới heightmap / biome / tài nguyên lưu trong mảng liên tục (contiguous array).
#include "core/Types.hpp"

namespace wb {

struct WorldMap {
    int w = 0, h = 0;
    std::vector<Tile> tiles;
    std::vector<float> claim;       // điểm sức mạnh chiếm lãnh thổ (dùng tính biên giới)
    std::vector<int32_t> settlementOwner; // ô thuộc khu định cư nào (anchor tile), -1 nếu chưa gán
    std::vector<int32_t> bldAt;     // chỉ số công trình (kể cả công trường) tại ô, -1 nếu trống
    std::vector<uint8_t> fire;      // đang cháy: thời gian còn lại (đơn vị 0.1s), 0 = không cháy
    std::vector<int32_t> fireList;  // danh sách ô đang cháy
    std::vector<int32_t> dirty;     // các ô cần vẽ lại texture địa hình
    bool dirtyAll = true;
    bool ownerDirty = true;         // cần vẽ lại lớp lãnh thổ

    void init(int W, int H) {
        w = W; h = H;
        tiles.assign((size_t)W * H, Tile{});
        claim.assign((size_t)W * H, 0.f);
        settlementOwner.assign((size_t)W * H, -1);
        bldAt.assign((size_t)W * H, -1);
        fire.assign((size_t)W * H, 0);
        fireList.clear();
        dirty.clear();
        dirtyAll = true;
        ownerDirty = true;
    }
    int count() const { return w * h; }
    bool in(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    int idx(int x, int y) const { return y * w + x; }
    int X(int i) const { return i % w; }
    int Y(int i) const { return i / w; }
    Tile& at(int x, int y) { return tiles[idx(x, y)]; }
    const Tile& at(int x, int y) const { return tiles[idx(x, y)]; }
    bool isWater(int i) const { return tiles[i].height < 0; }
    bool isDeep(int i) const { return tiles[i].height < -5; }
    void markDirty(int i) {
        if (dirtyAll) return;
        dirty.push_back(i);
        if (dirty.size() > 40000) dirtyAll = true;
    }
};

}  // namespace wb
