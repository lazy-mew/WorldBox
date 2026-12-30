// Lưu thế giới vào bộ nhớ theo ô 1, 2, 3 (phím Ctrl+1..3 lưu, 1..3 mở) + hoàn tác lần mở gần nhất.
#include <cstdio>

#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {

class SnapshotPanel : public IPanel {
public:
    const char* key() const override { return "snapshots"; }
    const char* label() const override { return "Lưu trữ"; }
    int iconIndex() const override { return HudAssets::IconSave; }
    int order() const override { return 40; }

    void draw(HudContext& c) override {
        ImGui::SetNextWindowPos({730, 330}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({380, 215}, ImGuiCond_FirstUseEver);
        wood::begin("Lưu trữ thế giới (trong bộ nhớ)", &visible);
        for (int slot = 1; slot <= WorldSnapshots::kSlots; slot++) {
            const WorldSnapshots::Info& in = c.snaps.info(slot);
            ImGui::PushID(slot);
            ImGui::Text("Ô %d", slot);
            ImGui::SameLine(50);
            if (in.used) ImGui::TextDisabled("Năm %d • Dân %d • %d nước • %dx%d • %zu KB", in.year, in.pop, in.civs, in.size, in.size, in.bytes / 1024);
            else ImGui::TextDisabled("(trống)");
            if (wood::button(c.assets, "Lưu", {110, 28})) c.st.reqSnapSave = slot;
            ImGui::SameLine();
            ImGui::BeginDisabled(!in.used);
            if (wood::button(c.assets, "Mở", {110, 28})) c.st.reqSnapLoad = slot;
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::BeginDisabled(!c.snaps.has(0));
        if (wood::button(c.assets, "Hoàn tác lần mở gần nhất", {230, 28})) c.st.reqUndo = true;
        ImGui::EndDisabled();
        ImGui::TextDisabled("Phím: Ctrl+1/2/3 = lưu ô, 1/2/3 = mở ô");
        ImGui::End();
    }
};
WB_REGISTER_PANEL(SnapshotPanel, false)

}  // namespace wb
