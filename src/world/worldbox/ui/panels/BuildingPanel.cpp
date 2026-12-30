// Thông tin công trình đang được chọn bằng công cụ Quan sát.
#include <algorithm>

#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"
#include "systems/BuildSystem.hpp"

namespace wb {

class BuildingPanel : public IPanel {
public:
    const char* key() const override { return "building"; }
    const char* label() const override { return "Công trình"; }
    bool showInTopBar() const override { return false; }
    void draw(HudContext& c) override {
        const Sim& s = c.sim; HudState& st = c.st;
        if (st.selectedBuilding < 0 || st.selectedBuilding >= (int)s.blds.size()) return;
        const Building& b = s.blds[st.selectedBuilding];
        if (!b.alive) { st.selectedBuilding = -1; return; }
        const BuildingDef& def = s.cfg.blds[b.type];
        ImGuiIO& io = ImGui::GetIO();
        ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 310, 46), ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(300, 250), ImGuiCond_Always);
        wood::begin("Thông tin công trình", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoCollapse);
        ImGui::TextColored(ImVec4(1, 0.86f, 0.47f, 1), "%s", def.name.c_str());
        ImGui::SameLine();
        ImGui::TextDisabled("(%s)", buildingCategoryName(def.category));
        if (const Civ* civ = s.civ(b.civ)) ImGui::TextDisabled("Thuộc: %s", s.civName(civ->id).c_str());
        ImGui::Text("Trạng thái: %s", b.done ? "Hoàn thành" : "Đang xây dựng");
        const float frac = b.done ? 1.0f : b.progress / std::max(1.0f, def.work);
        ImGui::ProgressBar(frac, ImVec2(-1, 0));
        ImGui::Text("Máu: %.0f / %.0f", b.hp, b.maxhp);
        ImGui::Separator();
        if (def.housing) ImGui::Text("- Chỗ ở: %d cư dân", def.housing);
        if (def.food) ImGui::Text("- Sản xuất: +%.2f lương thực/giây", def.food);
        if (def.research) ImGui::Text("- Nghiên cứu: +%.2f điểm/giây", def.research);
        if (def.craft) ImGui::Text("- Chế tạo vũ khí: x%.1f", def.craft);
        if (def.trade) ImGui::Text("- Thương mại: x%.1f", def.trade);
        if (def.stab) ImGui::Text("- Ổn định: +%.0f", def.stab);
        if (def.defense) ImGui::Text("- Phòng thủ: %.0f sát thương/giây", def.defense);
        if (def.train) ImGui::Text("- Huấn luyện lính: x%.1f", def.train);
        if (def.navalTraining) ImGui::Text("- Huấn luyện/đóng tàu: x%.1f", def.navalTraining);
        if (def.heal) ImGui::Text("- Hồi máu bán kính %.0f ô", def.heal);
        if (def.dropoff) ImGui::Text("- Kho nhận tài nguyên");
        if (def.harbor) ImGui::Text("- Hỗ trợ thương thuyền ven biển");
        if (def.market) ImGui::Text("- Mở khả năng giao thương");
        if (def.claim) ImGui::Text("- Mở rộng lãnh thổ: %d ô", def.claim);
        if (b.type == BLD_STORAGE) {
            ImGui::Separator();
            ImGui::Text("Kho chứa: %.0f / 500 sức chứa", buildsys::storageUsed(b));
            ImGui::ProgressBar(buildsys::storageUsed(b) / 500.f, ImVec2(-1, 0));
            for (int r = R_WOOD; r < R_COUNT; r++)
                if (b.stock[r] > 0.01f) ImGui::Text("%s: %.1f", kResNames[r], b.stock[r]);
        }
        if (ImGui::Button("Đóng", ImVec2(-1, 0))) st.selectedBuilding = -1;
        ImGui::End();
    }
};
WB_REGISTER_PANEL(BuildingPanel, true)

}  // namespace wb
