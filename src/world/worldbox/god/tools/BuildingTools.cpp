#include "god/GodTool.hpp"

#include "systems/BuildSystem.hpp"

namespace wb {
namespace {

void appendBuildingVariants(ToolInfo& info, int firstType, int endType) {
    const Config defaults = Config::defaults();
    for (int type = firstType; type < endType; ++type)
        info.variants.push_back({defaults.blds[type].name, {}});
}

void placeFreeBuilding(ToolContext& ctx, int firstType, int endType) {
    Sim& sim = ctx.sim;
    if (!ctx.click) return;
    if (!sim.inMap(ctx.wx, ctx.wy)) {
        ctx.services.say("Hãy chọn một ô trên bản đồ");
        return;
    }
    const int tile = sim.tileOf(ctx.wx, ctx.wy);
    const int civId = sim.map.tiles[tile].ownerCivId;
    Civ* civ = sim.civ(civId);
    if (!civ || !civ->alive) {
        ctx.services.say("Hãy chọn ô thuộc lãnh thổ của một quốc gia");
        return;
    }
    const int type = firstType + ctx.variant();
    if (type < firstType || type >= endType) {
        ctx.services.say("Loại công trình được chọn không hợp lệ");
        return;
    }
    const BuildingDef& definition = sim.cfg.blds[type];
    if (!buildsys::canBuildAt(sim, *civ, type, tile)) {
        ctx.services.say("Ô đất không phù hợp hoặc đã có công trình");
        return;
    }
    if (definition.maxN > 0) {
        int count = 0;
        for (const Building& building : sim.blds)
            count += building.alive && building.civ == civId && building.type == type;
        if (count >= definition.maxN) {
            ctx.services.say("Quốc gia đã đạt giới hạn công trình này");
            return;
        }
    }
    if (buildsys::place(sim, civId, type, tile, true) < 0) {
        ctx.services.say("Không thể đặt công trình tại ô này");
        return;
    }
    ctx.services.say("Đã ban tặng " + definition.name + " cho " + sim.civName(civId) +
                     " (miễn phí)");
}

class CivicBuildingTool final : public IGodTool {
public:
    CivicBuildingTool() {
        info_ = {"place_building", "Đặt công trình", "Chọn công trình rồi đặt miễn phí trên lãnh thổ quốc gia",
                 ToolGroup::Construction, 0};
        appendBuildingVariants(info_, BLD_TOWNHALL, BLD_PLAZA);
    }

    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& ctx) override { placeFreeBuilding(ctx, BLD_TOWNHALL, BLD_PLAZA); }

private:
    ToolInfo info_;
};

class SpecialBuildingTool final : public IGodTool {
public:
    SpecialBuildingTool() {
        info_ = {"place_special_building", "Đặt chuyên dụng", "Đặt miễn phí công trình chính trị, học thuật hoặc quân sự",
                 ToolGroup::AdvancedConstruction, 0};
        appendBuildingVariants(info_, BLD_PLAZA, BLD_COUNT);
    }

    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& ctx) override { placeFreeBuilding(ctx, BLD_PLAZA, BLD_COUNT); }

private:
    ToolInfo info_;
};

}  // namespace

WB_REGISTER_TOOL(CivicBuildingTool)
WB_REGISTER_TOOL(SpecialBuildingTool)

}  // namespace wb
