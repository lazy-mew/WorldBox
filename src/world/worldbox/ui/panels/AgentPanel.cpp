// Bảng Agent-RL: đặt tên, chọn tộc và điểm spawn, xem trạng thái học, đến xem / theo dõi vị trí bất cứ lúc nào.
#include <cstdio>

#include "imgui.h"
#include "systems/MissionSystem.hpp"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {

class AgentPanel : public IPanel {
public:
    const char* key() const override { return "agents"; }
    const char* label() const override { return "Agent"; }
    int iconIndex() const override { return HudAssets::IconAgent; }
    int order() const override { return 30; }

    void draw(HudContext& c) override {
        Sim& s = c.sim;
        ImGui::SetNextWindowPos({730, 50}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({420, 560}, ImGuiCond_FirstUseEver);
        wood::begin("Agent & Nhiệm vụ", &visible);

        static const char* races[RACE_COUNT] = {"Người", "Yêu tinh", "Orc", "Người lùn"};
        ImGui::InputText("Tên agent", c.tool.agentName, sizeof(c.tool.agentName));
        ImGui::Combo("Tộc", &c.tool.race, races, RACE_COUNT);
        const char* current = c.tool.mission < 0 ? "AI tự học (RL)" : mission::name(c.tool.mission);
        if (ImGui::BeginCombo("Nhiệm vụ", current)) {
            for (int t = 0; t < MIS_COUNT; t++)
                if (ImGui::Selectable(mission::name(t), c.tool.mission == t)) { c.tool.mission = t; c.tool.missionTarget = -1; }
            if (ImGui::Selectable("AI tự học (RL)", c.tool.mission < 0)) c.tool.mission = -1;
            ImGui::EndCombo();
        }
        if (c.tool.mission >= 0) ImGui::TextDisabled("%s", mission::help(c.tool.mission));
        if (c.tool.mission >= 0 && mission::needsCiv(c.tool.mission)) {
            const Civ* sel = s.civ(c.tool.missionCiv);
            const std::string label = sel && sel->alive ? s.civName(sel->id) : "(chọn vương quốc)";
            if (ImGui::BeginCombo("Mục tiêu", label.c_str())) {
                for (const Civ& civ : s.civs)
                    if (civ.alive && ImGui::Selectable((s.civName(civ.id) + "##" + std::to_string(civ.id)).c_str(), c.tool.missionCiv == civ.id))
                        c.tool.missionCiv = civ.id;
                ImGui::EndCombo();
            }
        }
        if (c.tool.mission == MIS_EXPLORE || c.tool.mission == MIS_SETTLE) {
            if (wood::button(c.assets, "Chọn đích", {130, 28}, c.tool.tool == "agent_target", "Bấm lên bản đồ để chọn nơi đến")) c.tool.tool = "agent_target";
            ImGui::SameLine();
            if (c.tool.missionTarget >= 0) ImGui::Text("đích (%d, %d)", c.tool.missionTarget % s.map.w, c.tool.missionTarget / s.map.w);
            else ImGui::TextDisabled("đích: tự chọn");
        }
        if (wood::button(c.assets, "Đặt lên bản đồ", {180, 30}, c.tool.tool == "place_agent", "Bấm lên bản đồ để đặt agent")) {
            c.tool.tool = "place_agent"; c.tool.variant = c.tool.race;
        }
        ImGui::SameLine();
        if (wood::button(c.assets, "Tạo ngẫu nhiên", {170, 30})) { c.tool.variant = c.tool.race; c.st.reqInstantTool = "random_agent"; }
        ImGui::Separator();

        uint32_t removeId = 0;
        for (const Mission& m : s.missions) {
            ImGui::PushID((int)m.id);
            const int i = mission::indexOf(s, m.id);
            const auto nm = s.missionNames.find(m.id);
            ImGui::TextColored({1, 0.9f, 0.5f, 1}, "%s", nm != s.missionNames.end() ? nm->second.c_str() : "Agent");
            ImGui::SameLine();
            ImGui::TextDisabled("%s • %s", mission::name(m.type), m.done ? (m.failed ? "thất bại" : "hoàn thành") : i < 0 ? "đang hồi sinh" : "đang làm");
            ImGui::ProgressBar(m.progress, {220, 12});
            if (i >= 0) {
                ImGui::SameLine(); ImGui::TextDisabled("máu %.0f • (%d, %d)", s.ag.hp[i], (int)s.ag.x[i], (int)s.ag.y[i]);
                if (ImGui::SmallButton("Đến xem")) { c.cam.center = {s.ag.x[i], s.ag.y[i]}; c.cam.tilePx = std::max(c.cam.tilePx, 12.f); c.st.followAgent = 0; }
                ImGui::SameLine();
                const bool following = c.st.followAgent == m.id;
                if (ImGui::SmallButton(following ? "Thôi theo dõi" : "Theo dõi")) c.st.followAgent = following ? 0 : m.id;
                ImGui::SameLine();
                if (ImGui::SmallButton("Đổi tên")) s.ag.customName[i] = c.tool.agentName;
                ImGui::SameLine();
            }
            if (ImGui::SmallButton("Giải nhiệm")) removeId = m.id;
            ImGui::PopID();
            ImGui::Separator();
        }
        if (removeId) mission::remove(s, removeId);

        int shown = 0;
        for (size_t i = 0; i < s.ag.size(); i++) {
            const uint32_t id = s.ag.controllerId[i];
            if (!id || id >= kMissionIdBase || !(s.ag.flags[i] & F_RL_CONTROLLED)) continue;
            shown++;
            ImGui::PushID((int)id);
            const std::string name = i < s.ag.customName.size() && !s.ag.customName[i].empty() ? s.ag.customName[i] : "Agent";
            const bool following = c.st.followAgent == id;
            ImGui::TextColored({1, 0.9f, 0.5f, 1}, "%s", name.c_str());
            ImGui::SameLine(); ImGui::TextDisabled("#%u • %s • (%d, %d) • máu %.0f", id, s.cfg.races[s.ag.race[i]].name.c_str(), (int)s.ag.x[i], (int)s.ag.y[i], s.ag.hp[i]);
            if (auto st = c.agents.statusOf(id)) {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "Nhiệm vụ %.0f%%", st->taskProgress * 100.f);
                ImGui::ProgressBar(st->taskProgress, {200, 12}, buf);
                ImGui::SameLine();
                ImGui::TextDisabled("chết %zu • tập %zu • ε %.2f", st->deaths, st->completedEpisodes, st->explorationRate);
            }
            if (ImGui::TreeNode("Cảm biến")) { drawSensors(c, id); ImGui::TreePop(); }
            if (ImGui::SmallButton("Đến xem")) { c.cam.center = {s.ag.x[i], s.ag.y[i]}; c.cam.tilePx = std::max(c.cam.tilePx, 12.f); c.st.followAgent = 0; }
            ImGui::SameLine();
            if (ImGui::SmallButton(following ? "Thôi theo dõi" : "Theo dõi")) c.st.followAgent = following ? 0 : id;
            ImGui::SameLine();
            if (ImGui::SmallButton("Đổi tên")) s.ag.customName[i] = c.tool.agentName;
            ImGui::PopID();
            ImGui::Separator();
        }
        // agent đang chờ hồi sinh (đã chết, chưa xuất hiện lại)
        for (const auto& st : c.agents.statuses())
            if (st.awaitingSpawn) ImGui::TextDisabled("Agent #%u đang chờ hồi sinh", (unsigned)st.id);
        if (!shown && s.missions.empty()) ImGui::TextDisabled("Chưa có agent nào. Chọn nhiệm vụ rồi bấm \"Đặt lên bản đồ\".");
        ImGui::End();
    }

private:
    // Lưới 7x7 mà agent "nhìn thấy" (bước 2 ô) cùng các số đo chính trong vector quan sát.
    static void drawSensors(HudContext& c, uint32_t id) {
        using namespace worldbox::agent;
        auto ob = c.agents.observationOf(c.sim, id);
        if (!ob) { ImGui::TextDisabled("(chưa có dữ liệu)"); return; }
        const auto& f = ob->features;
        const float cell = 15.f;
        ImVec2 o = ImGui::GetCursorScreenPos();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (int gy = 0; gy < PatchSide; gy++)
            for (int gx = 0; gx < PatchSide; gx++) {
                const size_t b = PatchOffset + (size_t)(gy * PatchSide + gx) * PatchChannels;
                ImU32 col = IM_COL32(70, 140, 60, 255);                                       // đất đi được
                if (f[b + PatchElevation] > 0.5f) col = IM_COL32(140, 130, 120, 255);          // cao (núi)
                if (f[b + PatchBlocked] > 0.5f) col = IM_COL32(30, 70, 140, 255);              // bị chặn (nước)
                if (f[b + PatchResource] > 0.5f) col = IM_COL32(40, 190, 90, 255);
                if (f[b + PatchBuilding] > 0.f) col = IM_COL32(200, 170, 90, 255);
                if (f[b + PatchHazard] > 0.f) col = IM_COL32(240, 90, 30, 255);
                ImVec2 p0{o.x + gx * (cell + 1), o.y + gy * (cell + 1)}, p1{p0.x + cell, p0.y + cell};
                dl->AddRectFilled(p0, p1, col);
                const float own = f[b + PatchOwnership];
                if (own != 0.f) dl->AddRect(p0, p1, own > 0 ? IM_COL32(120, 255, 120, 255) : own < -0.75f ? IM_COL32(255, 60, 60, 255) : IM_COL32(255, 210, 90, 255), 0.f, 0, 1.5f);
                if (f[b + PatchExplored] < 0.5f) dl->AddRectFilled(p0, p1, IM_COL32(0, 0, 0, 90));   // chưa khám phá: tối hơn
                if (gx == PatchRadius && gy == PatchRadius) dl->AddCircleFilled({(p0.x + p1.x) / 2, (p0.y + p1.y) / 2}, 3.f, IM_COL32(255, 255, 255, 255));
            }
        ImGui::Dummy({PatchSide * (cell + 1), PatchSide * (cell + 1)});
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::TextDisabled("Thú nguy hiểm: %.0f • con mồi: %.0f", f[EnvOffset] * 8, f[EnvOffset + 1] * 8);
        ImGui::TextDisabled("Đồng minh quanh: %.0f • địch: %.0f", f[EnvOffset + 2] * 16, f[EnvOffset + 3] * 16);
        ImGui::TextDisabled("Hải lưu: %.2f • gần biển: %s", f[EnvOffset + 6], f[EnvOffset + 14] > 0.5f ? "có" : "không");
        ImGui::TextDisabled("Quan hệ nước mục tiêu: %.2f", f[DiplomacyOffset + 1]);
        ImGui::TextDisabled("Ổn định %.0f%% • lương thực %.0f%%", f[DiplomacyOffset + 6] * 100, f[DiplomacyOffset + 7] * 100);
        ImGui::EndGroup();
    }
};
WB_REGISTER_PANEL(AgentPanel, false)

}  // namespace wb
