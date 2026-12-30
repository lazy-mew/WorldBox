// Bảng điều khiển chỉ số cơ bản của các tộc: máu, tấn công, tốc độ, trí thông minh, tuổi thọ, sinh sản + số liệu sống.
#include <algorithm>
#include <cstdio>

#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {
namespace {

void statBar(const char* label, float frac, const char* text, ImVec4 color) {
    ImGui::TextUnformatted(label);
    ImGui::SameLine(95);
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, color);
    ImGui::ProgressBar(std::clamp(frac, 0.f, 1.f), ImVec2(190, 14), text);
    ImGui::PopStyleColor();
}

}  // namespace

class RaceStatsPanel : public IPanel {
public:
    const char* key() const override { return "races"; }
    const char* label() const override { return "Chỉ số tộc"; }
    int iconIndex() const override { return HudAssets::IconRaces; }
    int order() const override { return 20; }

    void draw(HudContext& c) override {
        const Sim& s = c.sim;
        const ImVec2 display = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({390, 50}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({350, std::clamp(display.y - 60.f, 360.f, 690.f)}, ImGuiCond_FirstUseEver);
        wood::begin("Chỉ số các tộc", &visible);
        float maxHp = 1, maxAtk = 1, maxSpd = 1, maxLife = 1, maxBirth = 1;
        for (const RaceDef& r : s.cfg.races) {
            maxHp = std::max(maxHp, r.hp); maxAtk = std::max(maxAtk, r.attack); maxSpd = std::max(maxSpd, r.speed);
            maxLife = std::max(maxLife, r.lifespan); maxBirth = std::max(maxBirth, r.birth);
        }
        for (int r = 0; r < RACE_COUNT; r++) {
            const RaceDef& rd = s.cfg.races[r];
            int n = 0, soldiers = 0; float hpSum = 0, ageSum = 0;
            for (size_t i = 0; i < s.ag.size(); i++)
                if (!(s.ag.flags[i] & F_DEAD) && s.ag.race[i] == r) { n++; hpSum += s.ag.hp[i]; ageSum += s.ag.age[i]; soldiers += s.ag.role[i] == ROLE_SOLDIER; }
            int civs = 0;
            for (const Civ& cv : s.civs) civs += cv.alive && cv.race == r;
            const ImVec4 tc{rd.color.r / 255.f, rd.color.g / 255.f, rd.color.b / 255.f, 1};
            IconImage ic = c.assets.icon({"human", 3, r});
            if (ic.valid()) { ImGui::Image(ic.tex, {34 * ic.aspect, 34}, ic.uv0, ic.uv1); ImGui::SameLine(); }
            ImGui::BeginGroup();
            ImGui::TextColored(tc, "%s", rd.name.c_str());
            ImGui::TextDisabled("Dân %d • Lính %d • Vương quốc %d", n, soldiers, civs);
            ImGui::EndGroup();
            char buf[48];
            std::snprintf(buf, sizeof(buf), "%.0f", rd.hp);                 statBar("Máu", rd.hp / maxHp, buf, {0.85f, 0.25f, 0.25f, 1});
            std::snprintf(buf, sizeof(buf), "%.1f", rd.attack);             statBar("Tấn công", rd.attack / maxAtk, buf, {0.9f, 0.55f, 0.2f, 1});
            std::snprintf(buf, sizeof(buf), "%.2f ô/s", rd.speed);          statBar("Tốc độ", rd.speed / maxSpd, buf, {0.3f, 0.75f, 0.9f, 1});
            std::snprintf(buf, sizeof(buf), "%d%%", (int)(rd.intel * 100)); statBar("Thông minh", rd.intel, buf, {0.65f, 0.45f, 0.95f, 1});
            std::snprintf(buf, sizeof(buf), "%.0f năm", rd.lifespan);       statBar("Tuổi thọ", rd.lifespan / maxLife, buf, {0.5f, 0.85f, 0.45f, 1});
            std::snprintf(buf, sizeof(buf), "x%.2f", rd.birth);             statBar("Sinh sản", rd.birth / maxBirth, buf, {0.95f, 0.75f, 0.35f, 1});
            if (n) ImGui::TextDisabled("Máu TB %.0f • tuổi TB %.1f", hpSum / n, ageSum / n);
            ImGui::Separator();
        }
        ImGui::End();
    }
};
WB_REGISTER_PANEL(RaceStatsPanel, false)

}  // namespace wb
