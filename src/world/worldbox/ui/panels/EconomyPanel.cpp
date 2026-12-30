// Bảng Kinh tế: giá theo cung cầu, biểu đồ giá, đoàn buôn đang đi, cướp/phù thủy và mùa.
#include <string>

#include "imgui.h"
#include "systems/FrontierSystem.hpp"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {

class EconomyPanel : public IPanel {
public:
    const char* key() const override { return "economy"; }
    const char* label() const override { return "Kinh tế"; }
    int order() const override { return 25; }
    void draw(HudContext& c) override {
        Sim& s = c.sim;
        ImGui::SetNextWindowPos({760, 50}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({420, 560}, ImGuiCond_FirstUseEver);
        wood::begin("Kinh tế & Thế giới", &visible);
        ImGui::Text("Mùa %s", frontier::seasonName(frontier::season(s)));
        ImGui::Checkbox("Hiện đường buôn", &s.showRoutes);
        ImGui::Checkbox("Thiên tai tự nhiên", &s.disasters);
        ImGui::Separator();
        static const ImVec4 colors[GOOD_COUNT] = {{0.95f, 0.8f, 0.3f, 1}, {0.55f, 0.8f, 0.35f, 1}, {0.75f, 0.75f, 0.8f, 1}, {0.9f, 0.55f, 0.35f, 1}};
        ImGui::Text("Giá trung bình thế giới (1.0 = đủ dùng)");
        for (int g = 0; g < GOOD_COUNT; g++) {
            std::vector<float> h;
            for (const PriceSample& p : s.priceHistory) h.push_back(p.p[g]);
            const std::string label = std::string(frontier::goodName(g)) + (h.empty() ? "" : " " + std::to_string(h.back()).substr(0, 4));
            ImGui::PushStyleColor(ImGuiCol_PlotLines, colors[g]);
            ImGui::PlotLines(("##p" + std::to_string(g)).c_str(), h.data(), (int)h.size(), 0, nullptr, 0.f, 4.f, {250, 36});
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::TextColored(colors[g], "%s", label.c_str());
        }
        if (const Civ* sel = s.civ(c.st.selectedCiv)) {
            ImGui::Separator();
            ImGui::Text("Giá tại %s", s.civName(sel->id).c_str());
            for (int g = 0; g < GOOD_COUNT; g++) ImGui::BulletText("%s: %.2f", frontier::goodName(g), frontier::price(s, sel->id, g));
        }
        ImGui::Separator();
        ImGui::Text("Đoàn buôn đang đi: %d", (int)s.caravans.size());
        for (const Caravan& cv : s.caravans)
            ImGui::BulletText("%s -> %s (%.0f, %s)", s.civName(cv.from).c_str(), s.civName(cv.to).c_str(), cv.amount, cv.sea ? "đường biển" : "đường bộ");
        ImGui::Separator();
        int n[ROGUE_COUNT] = {0};
        for (const Rogue& g : s.rogues) n[g.type]++;
        for (int t = 0; t < ROGUE_COUNT; t++) ImGui::Text("%s: %d", frontier::rogueName(t), n[t]);
        ImGui::End();
    }
};
WB_REGISTER_PANEL(EconomyPanel, false)

}  // namespace wb
