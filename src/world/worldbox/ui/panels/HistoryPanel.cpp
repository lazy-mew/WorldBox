#include <cstdio>

#include "imgui-SFML.h"
#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {
namespace {
static ImVec4 col(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }
void historyWindow(const Sim& s, bool& visible) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(8, io.DisplaySize.y - 230), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 220), ImGuiCond_FirstUseEver);
    wood::begin("Sổ cái Lịch sử Thế giới", &visible);
    ImGui::BeginChild("##hist", ImVec2(0, 0), false);
    static size_t lastN = 0;
    for (const HistEntry& h : s.history) {
        ImVec4 c = col(210, 210, 210);
        switch (h.kind) {
            case 1: c = col(255, 110, 100); break;
            case 2: c = col(120, 220, 255); break;
            case 3: c = col(255, 220, 120); break;
            case 4: c = col(255, 160, 70); break;
            case 5: c = col(130, 230, 140); break;
            default: break;
        }
        ImGui::PushStyleColor(ImGuiCol_Text, c);
        ImGui::TextWrapped("Năm %d: %s", h.year, h.text.c_str());
        ImGui::PopStyleColor();
    }
    if (s.history.size() != lastN) { ImGui::SetScrollHereY(1.0f); lastN = s.history.size(); }
    ImGui::EndChild();
    ImGui::End();
}

}  // namespace

class HistoryPanel : public IPanel {
public:
    const char* key() const override { return "history"; }
    const char* label() const override { return "Lịch sử"; }
    int iconIndex() const override { return HudAssets::IconHistory; }
    int order() const override { return 50; }
    void draw(HudContext& c) override { historyWindow(c.sim, visible); }
};
WB_REGISTER_PANEL(HistoryPanel, false)

}  // namespace wb
