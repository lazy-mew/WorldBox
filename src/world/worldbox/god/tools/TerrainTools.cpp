// Công cụ chỉnh sửa địa hình: Quan sát, Nâng đất, Hạ đất, Vẽ địa hình, Trồng cây, Tẩy xoá.
#include "god/ToolUtil.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/FireSystem.hpp"
#include "systems/TerrainGen.hpp"

namespace wb {
namespace {

using godutil::BrushPulse;
using godutil::forBrush;

class InspectTool : public IGodTool {
public:
    InspectTool() {
        info_ = {"inspect", "Quan sát", "Xem thông tin ô / công trình; kéo chuột trái để di chuyển bản đồ", ToolGroup::Power, 0, {"tools", 0, 0}};
        info_.panWithLeftDrag = true; info_.showPreview = false;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext&) override {}   // việc chọn công trình do chương trình chính xử lý khi tool == inspect
private:
    ToolInfo info_;
};

class HeightTool : public IGodTool {
public:
    HeightTool(const char* id, const char* label, const char* hint, int order, int col, int sign) : sign_(sign) {
        info_ = {id, label, hint, ToolGroup::Power, order, {"tools", col, 0}};
        info_.usesBrush = true; info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!pulse_.fire(c)) return;
        Sim& s = c.sim;
        forBrush(s, c.wx, c.wy, c.brush(), [&](int i, float d) {
            const int dh = (int)std::lround(3 * (1.0f - d * 0.6f)) * sign_;
            s.map.tiles[i].height = (int8_t)std::clamp((int)s.map.tiles[i].height + dh, -20, 100);
            terrain::refreshTile(s, i);
        });
    }
private:
    ToolInfo info_; int sign_; BrushPulse pulse_;
};
class RaiseTool : public HeightTool { public: RaiseTool() : HeightTool("raise", "Nâng đất", "Nâng địa hình (giữ chuột để vẽ)", 1, 1, +1) {} };
class LowerTool : public HeightTool { public: LowerTool() : HeightTool("lower", "Hạ đất", "Hạ địa hình, tạo biển và vực", 2, 2, -1) {} };

// Vẽ địa hình: mỗi bioma là một biến thể (một ô trên trang "Địa hình").
class PaintTool : public IGodTool {
public:
    PaintTool() {
        info_ = {"paint", "Vẽ địa hình", "Đổi bioma của vùng cọ", ToolGroup::Terrain, 0, {"tools", 3, 0}};
        static const char* names[B_COUNT] = {"Nước", "Đồng bằng", "Đá lửa", "Sa mạc", "Rừng rậm", "Băng giá", "Núi"};
        for (int b = 0; b < B_COUNT; b++) info_.variants.push_back({names[b], {}});   // không có ảnh phù hợp -> chữ trắng
        info_.usesBrush = true; info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!pulse_.fire(c)) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        const int biome = std::clamp(c.variant(), 0, (int)B_COUNT - 1);
        forBrush(s, c.wx, c.wy, c.brush(), [&](int i, float) {
            Tile& t = m.tiles[i];
            if (biome == B_WATER) t.height = (int8_t)std::min((int)t.height, -8);
            else if (biome == B_MOUNTAIN) t.height = (int8_t)std::max((int)t.height, 80);
            else {
                if (t.height < 0) t.height = 4;
                if (t.height > 70) t.height = 50;
            }
            const uint8_t old = t.biome;
            t.biome = (uint8_t)biome;
            if (old != t.biome) {
                t.resource = R_NONE; t.resourceHp = 0;
                if (t.biome != B_WATER && m.bldAt[i] < 0) {
                    uint8_t r = terrain::rollResource(s, i, 0.8f, false);
                    if (r) terrain::placeResource(t, r);
                }
            }
            if (t.biome == B_WATER && m.bldAt[i] >= 0) buildsys::destroy(s, m.bldAt[i], 0);
            m.markDirty(i);
            m.ownerDirty = true;
        });
    }
private:
    ToolInfo info_; BrushPulse pulse_;
};

class TreeTool : public IGodTool {
public:
    TreeTool() {
        info_ = {"tree", "Đặt cây cối", "Đặt cây lên các ô đất trống", ToolGroup::Terrain, 2, {"tools", 4, 0}};
        info_.usesBrush = true; info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!pulse_.fire(c)) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        forBrush(s, c.wx, c.wy, c.brush(), [&](int i, float) {
            Tile& t = m.tiles[i];
            if (t.height >= 0 && t.height <= 70 && t.resource == R_NONE && m.bldAt[i] < 0) {
                terrain::placeResource(t, R_WOOD);
                m.markDirty(i);
            }
        });
    }
private:
    ToolInfo info_; BrushPulse pulse_;
};

class PlaceResourceTool : public IGodTool {
public:
    PlaceResourceTool() {
        info_ = {"place_resource", "Đặt tài nguyên", "Chọn tài nguyên rồi đặt lên vùng cọ", ToolGroup::Terrain, 1};
        static const char* names[] = {
            "Gỗ", "Đá", "Vàng", "Sắt thô", "Kim cương", "Đá quý", "Titanium",
            "Thịt", "Sữa", "Xương", "Kim loại tinh luyện", "Cát", "Lúa"
        };
        for (const char* name : names) info_.variants.push_back({name, {}});
        info_.usesBrush = true; info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!pulse_.fire(c)) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        const uint8_t resource = static_cast<uint8_t>(R_WOOD + std::clamp(c.variant(), 0, (int)R_COUNT - 2));
        forBrush(s, c.wx, c.wy, c.brush(), [&](int i, float) {
            Tile& t = m.tiles[i];
            if (t.height >= 0 && m.bldAt[i] < 0) {
                terrain::placeResource(t, resource);
                m.markDirty(i);
            }
        });
    }
private:
    ToolInfo info_; BrushPulse pulse_;
};

class EraseTool : public IGodTool {
public:
    EraseTool() {
        info_ = {"erase", "Tẩy xoá", "Xoá tài nguyên, công trình, lửa và cư dân trong vùng cọ", ToolGroup::Power, 4, {"tools", 5, 0}};
        info_.usesBrush = true; info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!pulse_.fire(c)) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        forBrush(s, c.wx, c.wy, c.brush(), [&](int i, float) {
            Tile& t = m.tiles[i];
            t.resource = R_NONE; t.resourceHp = 0;
            m.fire[i] = 0;
            if (m.bldAt[i] >= 0) buildsys::destroy(s, m.bldAt[i], 0);
            m.markDirty(i);
        });
        const float r2 = (c.brush() + 0.5f) * (c.brush() + 0.5f);
        for (int i = 0; i < (int)s.ag.size(); i++) {
            const float dx = s.ag.x[i] - c.wx, dy = s.ag.y[i] - c.wy;
            if (dx * dx + dy * dy <= r2) s.ag.hp[i] = -1;
        }
        for (int i = (int)s.animals.size() - 1; i >= 0; i--) {
            const float dx = s.animals[i].x - c.wx, dy = s.animals[i].y - c.wy;
            if (dx * dx + dy * dy <= r2) { s.animals[i] = s.animals.back(); s.animals.pop_back(); }
        }
        s.animalVel.assign(s.animals.size(), Flow{});
    }
private:
    ToolInfo info_; BrushPulse pulse_;
};

WB_REGISTER_TOOL(InspectTool)
WB_REGISTER_TOOL(RaiseTool)
WB_REGISTER_TOOL(LowerTool)
WB_REGISTER_TOOL(PaintTool)
WB_REGISTER_TOOL(PlaceResourceTool)
WB_REGISTER_TOOL(TreeTool)
WB_REGISTER_TOOL(EraseTool)

}  // namespace
}  // namespace wb
