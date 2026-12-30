#include <cstdio>

#include "imgui-SFML.h"
#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {
namespace {
static ImVec4 col(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }
void minimap(const Sim& s, RenderSys& rs, CameraCtrl& cam, bool& visible) {
    ImGuiIO& io = ImGui::GetIO();
    const float S = 190;
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - S - 16, 46), ImGuiCond_FirstUseEver);
    wood::begin("Bản đồ", &visible, ImGuiWindowFlags_AlwaysAutoResize);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Image(rs.terrainTexture(), sf::Vector2f(S, S));
    ImGui::SetCursorScreenPos(p);
    ImGui::Image(rs.territoryTexture(), sf::Vector2f(S, S));
    ImGui::SetCursorScreenPos(p);
    ImGui::InvisibleButton("##mm", ImVec2(S, S));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDown(0)) {
        ImVec2 mp = ImGui::GetMousePos();
        cam.center = {(mp.x - p.x) / S * s.map.w, (mp.y - p.y) / S * s.map.h};
        cam.clampCenter();
    }
    // khung camera
    sf::Vector2u win = cam.window();
    float vw = win.x / cam.tilePx / s.map.w * S, vh = win.y / cam.tilePx / s.map.h * S;
    float cx = p.x + cam.center.x / s.map.w * S, cy = p.y + cam.center.y / s.map.h * S;
    ImGui::GetWindowDrawList()->AddRect(ImVec2(std::max(p.x, cx - vw / 2), std::max(p.y, cy - vh / 2)),
                                        ImVec2(std::min(p.x + S, cx + vw / 2), std::min(p.y + S, cy + vh / 2)), IM_COL32(255, 255, 255, 220));
    ImGui::End();
}

}  // namespace

class MinimapPanel : public IPanel {
public:
    const char* key() const override { return "minimap"; }
    const char* label() const override { return "Bản đồ"; }
    int iconIndex() const override { return HudAssets::IconMap; }
    int order() const override { return 60; }
    void draw(HudContext& c) override { minimap(c.sim, c.rs, c.cam, visible); }
};
WB_REGISTER_PANEL(MinimapPanel, false)

}  // namespace wb
