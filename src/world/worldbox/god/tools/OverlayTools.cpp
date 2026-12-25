#include "god/GodTool.hpp"

namespace wb {
namespace {

class ToggleKingdomTerritoryTool : public IGodTool {
public:
    ToggleKingdomTerritoryTool() {
        info_ = {"toggle_kingdom_territory", "Vương quốc",
                 "Bật hoặc tắt màu và ranh giới lãnh thổ giữa các vương quốc",
                 ToolGroup::Power, 10};
        info_.instant = true;
        info_.showPreview = false;
    }

    const ToolInfo& info() const override { return info_; }

    void use(ToolContext& ctx) override {
        if (!ctx.services.toggleOverlay) {
            ctx.services.say("Không thể đổi lớp hiển thị lãnh thổ trong ngữ cảnh hiện tại");
            return;
        }
        ctx.services.toggleOverlay(GodServices::Overlay::KingdomTerritory);
    }

private:
    ToolInfo info_;
};

class ToggleSettlementTerritoriesTool : public IGodTool {
public:
    ToggleSettlementTerritoriesTool() {
        info_ = {"toggle_settlement_territories", "Làng/TP",
                 "Bật hoặc tắt tên và ranh giới các làng, thành phố và thủ đô",
                 ToolGroup::Power, 11};
        info_.instant = true;
        info_.showPreview = false;
    }

    const ToolInfo& info() const override { return info_; }

    void use(ToolContext& ctx) override {
        if (!ctx.services.toggleOverlay) {
            ctx.services.say("Không thể đổi lớp hiển thị khu định cư trong ngữ cảnh hiện tại");
            return;
        }
        ctx.services.toggleOverlay(GodServices::Overlay::SettlementTerritories);
    }

private:
    ToolInfo info_;
};

}  // namespace

WB_REGISTER_TOOL(ToggleKingdomTerritoryTool)
WB_REGISTER_TOOL(ToggleSettlementTerritoriesTool)

}  // namespace wb
