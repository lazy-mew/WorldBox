#include "ui/WoodSkin.hpp"

#include <algorithm>
#include <cstring>
#include <string>

namespace wb {
namespace wood {

void drawPanelBackground(ImDrawList* dl, const HudAssets& a, const Layout& l) {
    IconImage bar = a.bar();
    if (bar.valid()) dl->AddImage(bar.tex, l.pos, {l.pos.x + l.size.x, l.pos.y + l.size.y}, bar.uv0, bar.uv1);
    else dl->AddRectFilled(l.pos, {l.pos.x + l.size.x, l.pos.y + l.size.y}, IM_COL32(60, 50, 40, 230), 8.f);
}

void drawFrame(ImDrawList* dl, const HudAssets& a, ImVec2 p0, ImVec2 p1, ImU32 tint, float corner) {
    IconImage bar = a.bar();
    if (!bar.valid()) { dl->AddRectFilled(p0, p1, IM_COL32(70, 58, 42, 235), 5.f); dl->AddRect(p0, p1, IM_COL32(150, 110, 60, 255), 5.f, 0, 2.f); return; }
    // vùng nguồn: ô đầu tiên cùng viền kim loại
    const float sx0 = kColX[0] - kFrame, sy0 = kRowY[0] - kFrame, sw = kSlotSize + 2 * kFrame;
    const float b = 30.f;                                   // độ dày viền (px nguồn)
    const float w = p1.x - p0.x, h = p1.y - p0.y;
    const float c = std::min({corner, w * 0.3f, h * 0.4f});
    const float xs[4] = {p0.x, p0.x + c, p1.x - c, p1.x}, ys[4] = {p0.y, p0.y + c, p1.y - c, p1.y};
    const float us[4] = {sx0 / kSrcW, (sx0 + b) / kSrcW, (sx0 + sw - b) / kSrcW, (sx0 + sw) / kSrcW};
    const float vs[4] = {sy0 / kSrcH, (sy0 + b) / kSrcH, (sy0 + sw - b) / kSrcH, (sy0 + sw) / kSrcH};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            dl->AddImage(bar.tex, {xs[i], ys[j]}, {xs[i + 1], ys[j + 1]}, {us[i], vs[j]}, {us[i + 1], vs[j + 1]}, tint);
}

void textShadow(ImDrawList* dl, ImFont* font, float size, ImVec2 p, ImU32 col, const char* text) {
    dl->AddText(font, size, {p.x + 1, p.y + 1}, IM_COL32(0, 0, 0, 220), text);
    dl->AddText(font, size, p, col, text);
}

static const HudAssets* g_assets = nullptr;
void setAssets(const HudAssets* a) { g_assets = a; }

void nineSlice(ImDrawList* dl, const HudAssets::UiImage& img, float sx, float sy, float sw, float sh, float b,
               ImVec2 p0, ImVec2 p1, float c, ImU32 tint) {
    const float W = (float)img.w, H = (float)img.h;
    c = std::min({c, (p1.x - p0.x) * 0.5f, (p1.y - p0.y) * 0.5f});
    const float xs[4] = {p0.x, p0.x + c, p1.x - c, p1.x}, ys[4] = {p0.y, p0.y + c, p1.y - c, p1.y};
    const float us[4] = {sx / W, (sx + b) / W, (sx + sw - b) / W, (sx + sw) / W};
    const float vs[4] = {sy / H, (sy + b) / H, (sy + sh - b) / H, (sy + sh) / H};
    for (int j = 0; j < 3; j++)
        for (int i = 0; i < 3; i++)
            dl->AddImage(img.tex, {xs[i], ys[j]}, {xs[i + 1], ys[j + 1]}, {us[i], vs[j]}, {us[i + 1], vs[j + 1]}, tint);
}

bool begin(const char* name, bool* open, ImGuiWindowFlags flags) {
    const bool themed = g_assets && g_assets->uiWindow().valid();
    if (themed) ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0, 0, 0, 0));
    const bool visible = ImGui::Begin(name, open, flags);
    if (themed) ImGui::PopStyleColor();
    if (themed && visible) {
        const ImVec2 pos = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
        const float top = (flags & ImGuiWindowFlags_NoTitleBar) ? 0.f : ImGui::GetFrameHeight();
        const auto& w = g_assets->uiWindow();
        nineSlice(ImGui::GetWindowDrawList(), w, 0, 0, (float)w.w, (float)w.h, 24.f, {pos.x, pos.y + top}, {pos.x + size.x, pos.y + size.y}, 14.f);
    }
    return visible;
}

bool button(const HudAssets& a, const char* label, ImVec2 size, bool active, const char* tooltip, int iconIndex) {
    ImGui::PushID(label);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton("##wb", size);
    const bool hov = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p1{p0.x + size.x, p0.y + size.y};
    const auto& ub = a.uiButton();
    if (ub.valid()) {
        const float cellW = ub.w / 3.f;                         // 3 trạng thái ghép ngang
        const int state = held ? 2 : hov ? 1 : 0;
        nineSlice(dl, ub, cellW * state, 0, cellW, (float)ub.h, 14.f, p0, p1, std::min(10.f, size.y * 0.33f));
    } else {
        ImU32 tint = held ? IM_COL32(190, 190, 190, 255) : hov ? IM_COL32(255, 245, 225, 255) : IM_COL32(235, 225, 210, 255);
        drawFrame(dl, a, p0, p1, tint, std::min(10.f, size.y * 0.33f));
    }
    if (active) {
        dl->AddRect({p0.x + 3, p0.y + 3}, {p1.x - 3, p1.y - 3}, IM_COL32(255, 205, 70, 255), 4.f, 0, 2.f);
        dl->AddRectFilled({p0.x + 5, p0.y + 5}, {p1.x - 5, p1.y - 5}, IM_COL32(255, 200, 70, 50), 3.f);
    }
    // phần sau "##" là ID ẩn (quy ước của ImGui): "##tools" = nút chỉ có icon
    const char* hash = std::strstr(label, "##");
    const std::string shown = hash ? std::string(label, hash) : std::string(label);
    label = shown.c_str();
    const ImVec2 ts = shown.empty() ? ImVec2(0, ImGui::GetFontSize()) : ImGui::CalcTextSize(label);
    const IconImage ic = a.uiIcon(iconIndex);
    const float iconSz = std::min(22.f, size.y - 8.f);
    const float total = ts.x + (ic.valid() ? iconSz + (shown.empty() ? 0.f : 4.f) : 0.f);
    float x = p0.x + (size.x - total) * 0.5f + (held ? 1.f : 0.f);
    const float yOff = held ? 1.f : 0.f;
    if (ic.valid()) { dl->AddImage(ic.tex, {x, p0.y + (size.y - iconSz) * 0.5f + yOff}, {x + iconSz, p0.y + (size.y + iconSz) * 0.5f + yOff}, ic.uv0, ic.uv1); x += iconSz + 4.f; }
    textShadow(dl, ImGui::GetFont(), ImGui::GetFontSize(), {x, p0.y + (size.y - ts.y) * 0.5f + yOff},
               active ? IM_COL32(255, 232, 150, 255) : IM_COL32(255, 255, 255, 255), label);
    if (hov && tooltip) ImGui::SetTooltip("%s", tooltip);
    ImGui::PopID();
    return pressed;
}

}  // namespace wood
}  // namespace wb
