#pragma once
// Khung gỗ bar.png: dùng làm nền bảng công cụ (24 ô vuông) và làm nút gỗ cho thanh trên cùng.
#include "imgui.h"
#include "ui/HudAssets.hpp"

namespace wb {
namespace wood {

// Toạ độ trong ảnh bar.png gốc (864 x 1152): lưới 4 cột x 6 hàng ô vuông.
constexpr float kSrcW = 864.f, kSrcH = 1152.f;
constexpr int kCols = 4, kRows = 6, kSlotsPerPage = kCols * kRows;
constexpr float kColX[kCols] = {144.f, 300.f, 456.f, 609.f};
constexpr float kRowY[kRows] = {195.f, 346.f, 497.f, 648.f, 799.f, 948.f};
constexpr float kSlotSize = 108.f;          // phần ruột ô (không tính viền)
constexpr float kFrame = 13.f;              // viền kim loại quanh ruột ô
constexpr float kTitleCx = 432.f, kTitleCy = 94.f, kTitleW = 250.f;

struct Layout {
    ImVec2 pos, size;
    float scale() const { return size.x / kSrcW; }
    ImVec2 at(float sx, float sy) const { return {pos.x + sx * scale(), pos.y + sy * scale()}; }
    // ô số i (0..23): hình chữ nhật ruột ô
    void slot(int i, ImVec2& p0, ImVec2& p1) const {
        const int c = i % kCols, r = i / kCols;
        p0 = at(kColX[c], kRowY[r]);
        p1 = at(kColX[c] + kSlotSize, kRowY[r] + kSlotSize);
    }
};

void drawPanelBackground(ImDrawList* dl, const HudAssets& a, const Layout& l);
// Khung gỗ 9 mảnh (lấy từ một ô của bar.png) cho nút / bảng nhỏ.
void drawFrame(ImDrawList* dl, const HudAssets& a, ImVec2 p0, ImVec2 p1, ImU32 tint = IM_COL32_WHITE, float corner = 10.f);
// Vẽ ảnh 9 mảnh: vùng nguồn (sx,sy,sw,sh) px trong ảnh, viền nguồn `b` px, viền đích `c` px.
void nineSlice(ImDrawList* dl, const HudAssets::UiImage& img, float sx, float sy, float sw, float sh, float b,
               ImVec2 p0, ImVec2 p1, float c, ImU32 tint = IM_COL32_WHITE);
// Gán tài nguyên dùng chung cho wood::begin (HudManager gọi một lần).
void setAssets(const HudAssets* a);
// Thay cho ImGui::Begin: cửa sổ có nền khung đá + viền đồng (ảnh ui_window.png). Dùng ImGui::End() như bình thường.
bool begin(const char* name, bool* open = nullptr, ImGuiWindowFlags flags = 0);
// Nút gỗ chữ trắng; trả về true khi bấm. active: nút đang bật (viền vàng).
bool button(const HudAssets& a, const char* label, ImVec2 size, bool active = false, const char* tooltip = nullptr, int iconIndex = -1);
// Tiêu đề chữ có bóng
void textShadow(ImDrawList* dl, ImFont* font, float size, ImVec2 p, ImU32 col, const char* text);

}  // namespace wood
}  // namespace wb
