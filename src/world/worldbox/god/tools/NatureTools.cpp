// Quyền năng thiên nhiên: thiên tai, trồng rừng, gọi cướp và phù thủy.
#include <string>

#include "god/GodTool.hpp"
#include "systems/FrontierSystem.hpp"

namespace wb {
namespace {

class DisasterTool : public IGodTool {
public:
    DisasterTool() {
        info_ = {"disaster", "Thiên tai", "Chọn loại thiên tai rồi bấm lên bản đồ; cỡ cọ quyết định phạm vi", ToolGroup::Power, 10};
        for (int t = 0; t < DIS_COUNT; t++) info_.variants.push_back({frontier::disasterName(t), {}});
        info_.usesBrush = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        frontier::cast(c.sim, c.variant(), c.wx, c.wy, 4.f + c.brush() * 1.5f);
        c.services.say(frontier::disasterName(c.variant()));
    }
private:
    ToolInfo info_;
};
WB_REGISTER_TOOL(DisasterTool)

class ForestTool : public IGodTool {
public:
    ForestTool() {
        info_ = {"forest", "Trồng cây", "Giữ chuột để trồng rừng; thợ sẽ chặt lấy gỗ", ToolGroup::Terrain, 50};
        info_.usesBrush = true;
        info_.continuous = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override { frontier::plantForest(c.sim, c.wx, c.wy, c.brush(), c.click ? 0.45f : 0.05f); }
private:
    ToolInfo info_;
};
WB_REGISTER_TOOL(ForestTool)

class RogueTool : public IGodTool {
public:
    RogueTool() {
        info_ = {"spawn_rogue", "Kẻ tự do", "Thả cướp hoặc phù thủy lên đất liền", ToolGroup::Creature, 80};
        for (int t = 0; t < ROGUE_COUNT; t++) info_.variants.push_back({frontier::rogueName(t), {}});
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        c.services.say(frontier::spawnRogue(c.sim, c.variant(), c.wx, c.wy) ? std::string("Đã thả ") + frontier::rogueName(c.variant()) : std::string("Chỉ thả được trên đất liền"));
    }
private:
    ToolInfo info_;
};
WB_REGISTER_TOOL(RogueTool)

}  // namespace
}  // namespace wb
