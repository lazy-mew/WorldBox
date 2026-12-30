// Bảng "Tri thức": theo dõi trình độ của từng vương quốc.
//  - Bên trái: 8 lĩnh vực với bậc (viên ngọc) và thanh kinh nghiệm.
//  - Sơ đồ: mỗi hàng là một lĩnh vực, mỗi cột là một bậc; mỗi ô là một công trình / khả năng / trang bị sẽ mở khoá.
//    Ô xanh = đã mở, vàng = sắp mở, xám = chưa mở. Mũi tên vẽ tự động từ danh sách phụ thuộc trong cấu hình.
//  - Bên dưới: nhật ký sự kiện (lên bậc, mở khoá, tụt bậc...).
// Bảng chỉ hiển thị trạng thái đã được Sim cập nhật.
#include <algorithm>
#include <cmath>
#include <map>

#include "imgui.h"
#include "systems/knowledge/KnowledgeSystem.hpp"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {
namespace {

using namespace knowledge;

const char* kShort[kDomains] = {"Gỗ", "Đá", "Kim", "Nông", "Hải", "Quân", "Thương", "Học"};
constexpr float kNodeW = 142.f, kNodeH = 58.f, kCellW = 156.f, kLaneHeaderW = 190.f, kPad = 6.f;

ImU32 domainColor(const DomainDef& d, int alpha = 255) { return IM_COL32(d.r, d.g, d.b, alpha); }

void drawDomainIcon(ImDrawList* dl, const HudAssets& assets, int domain, ImVec2 p0, float size) {
    const HudAssets::UiImage& image = assets.uiDomains();
    if (!image.valid() || image.w < kDomains * 48 || image.h < 1 || domain < 0 || domain >= kDomains) {
        dl->AddCircleFilled({p0.x + size / 2, p0.y + size / 2}, size / 2 - 2, IM_COL32(200, 200, 200, 200));
        return;
    }
    const float W = (float)image.w;
    dl->AddImage(image.tex, p0, {p0.x + size, p0.y + size}, {domain * 48.f / W, 0.f}, {(domain + 1) * 48.f / W, 1.f});
}

void drawNode(ImDrawList* dl, const HudAssets::UiImage& image, ImVec2 p0, ImVec2 p1, int state) {
    if (image.valid() && image.w >= 3 && image.h > 0) {
        const float cw = image.w / 3.f, ch = (float)image.h, W = (float)image.w;
        const float b = 14.f, c = 10.f;
        const float sx = state == 2 ? 0.f : state == 1 ? cw : 2 * cw;      // 0 khoá | 1 sắp mở | 2 đã mở  -> cột ảnh
        const float xs[4] = {p0.x, p0.x + c, p1.x - c, p1.x}, ys[4] = {p0.y, p0.y + c, p1.y - c, p1.y};
        const float us[4] = {sx / W, (sx + b) / W, (sx + cw - b) / W, (sx + cw) / W};
        const float vs[4] = {0.f, b / ch, (ch - b) / ch, 1.f};
        for (int j = 0; j < 3; j++) for (int i = 0; i < 3; i++)
            dl->AddImage(image.tex, {xs[i], ys[j]}, {xs[i + 1], ys[j + 1]}, {us[i], vs[j]}, {us[i + 1], vs[j + 1]});
        return;
    }
    const ImU32 fill = state == 2 ? IM_COL32(34, 74, 40, 255) : state == 1 ? IM_COL32(74, 56, 22, 255) : IM_COL32(44, 42, 40, 255);
    const ImU32 edge = state == 2 ? IM_COL32(110, 220, 110, 255) : state == 1 ? IM_COL32(240, 190, 80, 255) : IM_COL32(120, 114, 106, 255);
    dl->AddRectFilled(p0, p1, fill, 8.f); dl->AddRect(p0, p1, edge, 8.f, 0, 2.f);
}

void drawPips(ImDrawList* dl, const HudAssets::UiImage& image, ImVec2 p, int level, int cap) {
    for (int i = 0; i < kMaxLevel; i++) {
        const ImVec2 a{p.x + i * 17.f, p.y}, b{a.x + 16.f, a.y + 16.f};
        const bool filled = i < level;
        if (image.valid() && image.w >= 32 && image.h >= 16) {
            const float W = (float)image.w;
            dl->AddImage(image.tex, a, b, {filled ? 0.f : 16.f / W, 0.f}, {filled ? 16.f / W : 1.f, 1.f},
                         i >= cap ? IM_COL32(255, 255, 255, 110) : IM_COL32_WHITE);
        } else dl->AddCircleFilled({a.x + 8, a.y + 8}, 6.f, filled ? IM_COL32(255, 214, 120, 255) : IM_COL32(50, 46, 40, 255));
    }
}

ImVec4 eventColor(KnowledgeEvent::Type t) {
    switch (t) {
        case KnowledgeEvent::LevelUp: return {0.55f, 0.95f, 0.55f, 1};
        case KnowledgeEvent::Unlocked: return {1.0f, 0.85f, 0.4f, 1};
        case KnowledgeEvent::LevelDown: case KnowledgeEvent::Lost: return {1.0f, 0.5f, 0.45f, 1};
        default: return {0.7f, 0.8f, 1.0f, 1};
    }
}

}  // namespace

class KnowledgePanel : public IPanel {
public:
    const char* key() const override { return "knowledge"; }
    const char* label() const override { return "Tri thức"; }
    int order() const override { return 25; }

    void draw(HudContext& c) override {
        const KnowledgeSystem& ks = c.sim.knowledge;

        const ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImGui::SetNextWindowPos({380, 48}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({std::max(640.f, std::min(1010.f, disp.x - 390.f)), std::max(420.f, std::min(640.f, disp.y - 60.f))}, ImGuiCond_FirstUseEver);
        if (!wood::begin("Tri thức của các vương quốc", &visible)) { ImGui::End(); return; }
        const Sim& s = c.sim;

        // ---- chọn vương quốc
        std::vector<int> ids;
        for (const Civ& cv : s.civs) if (cv.alive) ids.push_back(cv.id);
        if (ids.empty()) { ImGui::TextDisabled("Chưa có vương quốc nào."); ImGui::End(); return; }
        if (std::find(ids.begin(), ids.end(), selected_) == ids.end()) selected_ = (c.st.selectedCiv && std::find(ids.begin(), ids.end(), c.st.selectedCiv) != ids.end()) ? c.st.selectedCiv : ids.front();
        ImGui::SetNextItemWidth(320);
        if (ImGui::BeginCombo("Vương quốc", s.civName(selected_).c_str())) {
            for (int id : ids) {
                const Civ* cv = s.civ(id);
                ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(cv->color.r / 255.f, cv->color.g / 255.f, cv->color.b / 255.f, 1));
                if (ImGui::Selectable(s.civName(id).c_str(), id == selected_)) selected_ = id;
                ImGui::PopStyleColor();
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::TextDisabled("Bậc TB %.1f • mở %d/%zu • trần chung %d", ks.averageLevel(selected_), ks.unlockedCount(selected_), ks.config().unlocks.size(), ks.globalCap(selected_));
        ImGui::TextColored({0.45f, 0.9f, 0.45f, 1}, "■ Đã mở"); ImGui::SameLine();
        ImGui::TextColored({0.95f, 0.75f, 0.3f, 1}, "■ Sắp mở"); ImGui::SameLine();
        ImGui::TextColored({0.55f, 0.55f, 0.55f, 1}, "■ Chưa mở");

        drawChart(ks, s, c.assets, ImGui::GetContentRegionAvail().y - 150.f);
        drawLog(ks, s);
        ImGui::End();
    }

private:
    int selected_ = 0;
    void drawChart(const KnowledgeSystem& ks, const Sim& s, const HudAssets& assets, float height) {
        const KnowledgeConfig& cfg = ks.config();
        // bố cục: mỗi (lĩnh vực, bậc) có thể chứa nhiều ô xếp dọc
        std::map<std::pair<int, int>, int> stack;                 // (lane, col) -> số ô
        std::vector<int> order(cfg.unlocks.size(), 0);
        std::vector<int> laneRows(kDomains, 1);
        for (size_t i = 0; i < cfg.unlocks.size(); i++) {
            const UnlockDef& u = cfg.unlocks[i];
            const auto k = std::make_pair(idx(u.lane()), std::clamp(u.column(), 0, kMaxLevel));
            order[i] = stack[k]++;
            laneRows[k.first] = std::max(laneRows[k.first], stack[k]);
        }
        std::vector<float> laneTop(kDomains + 1, 0.f);
        for (int d = 0; d < kDomains; d++) laneTop[d + 1] = laneTop[d] + std::max(70.f, laneRows[d] * (kNodeH + kPad) + kPad);

        const float totalW = kLaneHeaderW + (kMaxLevel + 1) * kCellW + 10.f, totalH = laneTop[kDomains] + 30.f;
        ImGui::BeginChild("##knowledgeChart", {0, std::max(150.f, height)}, true, ImGuiWindowFlags_HorizontalScrollbar);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 o = ImGui::GetCursorScreenPos();
        ImFont* fontSmall = ImGui::GetFont();
        // tiêu đề cột
        for (int col = 0; col <= kMaxLevel; col++) {
            char buf[24]; std::snprintf(buf, sizeof(buf), "Bậc %d", col);
            const ImVec2 ts = ImGui::CalcTextSize(buf);
            dl->AddText({o.x + kLaneHeaderW + col * kCellW + (kCellW - ts.x) / 2, o.y + 2}, IM_COL32(255, 220, 140, 255), buf);
        }
        const float y0 = o.y + 24.f;
        // nền làn + tiêu đề lĩnh vực
        for (int d = 0; d < kDomains; d++) {
            const DomainDef& dd = cfg.domains[d];
            const ImVec2 a{o.x, y0 + laneTop[d]}, b{o.x + totalW - 10.f, y0 + laneTop[d + 1]};
            dl->AddRectFilled(a, b, d % 2 ? IM_COL32(255, 255, 255, 10) : IM_COL32(0, 0, 0, 40));
            drawDomainIcon(dl, assets, d, {a.x + 6, a.y + 6}, 34.f);
            dl->AddText({a.x + 46, a.y + 4}, domainColor(dd), dd.name.c_str());
            const int lv = ks.level(selected_, (Domain)d), cap = ks.cap(selected_, (Domain)d);
            drawPips(dl, assets.uiPips(), {a.x + 46, a.y + 24}, lv, cap);
            char buf[48]; std::snprintf(buf, sizeof(buf), "%d/%d", lv, cap);
            dl->AddText({a.x + 46 + 5 * 17 + 4, a.y + 24}, IM_COL32(220, 220, 220, 255), buf);
            const float pr = ks.progress01(selected_, (Domain)d);
            const ImVec2 bar0{a.x + 6, a.y + 46}, bar1{a.x + kLaneHeaderW - 10, a.y + 54};
            dl->AddRectFilled(bar0, bar1, IM_COL32(0, 0, 0, 160), 3.f);
            dl->AddRectFilled(bar0, {bar0.x + (bar1.x - bar0.x) * pr, bar1.y}, domainColor(dd), 3.f);
            if (lv >= cap && lv < kMaxLevel) dl->AddText(fontSmall, 11.f, {a.x + 6, a.y + 55}, IM_COL32(255, 140, 100, 255), "Kẹt trần (cần công trình)");
        }
        // vị trí các ô
        std::vector<ImVec2> pos(cfg.unlocks.size());
        for (size_t i = 0; i < cfg.unlocks.size(); i++) {
            const UnlockDef& u = cfg.unlocks[i];
            const int lane = idx(u.lane()), col = std::clamp(u.column(), 0, kMaxLevel);
            pos[i] = {o.x + kLaneHeaderW + col * kCellW + (kCellW - kNodeW) / 2, y0 + laneTop[lane] + kPad + order[i] * (kNodeH + kPad)};
        }
        // mũi tên (vẽ trước để nằm dưới các ô)
        for (size_t i = 0; i < cfg.unlocks.size(); i++) {
            const UnlockDef& u = cfg.unlocks[i];
            const int st = ks.state(selected_, (int)i);
            const ImU32 col = st == 2 ? IM_COL32(110, 220, 110, 200) : st == 1 ? IM_COL32(240, 190, 80, 200) : IM_COL32(120, 114, 106, 150);
            for (const std::string& a : u.requiresUnlocks) {
                const int j = cfg.unlockIndex(a);
                if (j < 0) continue;
                const ImVec2 p0{pos[j].x + kNodeW, pos[j].y + kNodeH / 2}, p1{pos[i].x, pos[i].y + kNodeH / 2};
                const float dx = std::max(30.f, std::fabs(p1.x - p0.x) * 0.4f);
                dl->AddBezierCubic(p0, {p0.x + dx, p0.y}, {p1.x - dx, p1.y}, p1, col, 2.f);
                dl->AddTriangleFilled({p1.x, p1.y}, {p1.x - 8, p1.y - 4.5f}, {p1.x - 8, p1.y + 4.5f}, col);
            }
        }
        // các ô
        const bool hovered = ImGui::IsWindowHovered();
        int hoverIdx = -1;
        for (size_t i = 0; i < cfg.unlocks.size(); i++) {
            const UnlockDef& u = cfg.unlocks[i];
            const int st = ks.state(selected_, (int)i);
            const ImVec2 p0 = pos[i], p1{p0.x + kNodeW, p0.y + kNodeH};
            drawNode(dl, assets.uiNode(), p0, p1, st);
            drawDomainIcon(dl, assets, idx(u.lane()), {p0.x + 6, p0.y + 6}, 26.f);
            // tên (tối đa 2 dòng) + yêu cầu rút gọn
            const std::string name = u.name;
            ImVec2 tp{p0.x + 36, p0.y + 4};
            dl->PushClipRect({p0.x + 34, p0.y + 3}, {p1.x - 4, p1.y - 14}, true);
            dl->AddText(fontSmall, 13.f, tp, st == 0 ? IM_COL32(170, 168, 160, 255) : IM_COL32(255, 255, 255, 255), name.c_str(), nullptr, kNodeW - 40);
            dl->PopClipRect();
            std::string req;
            for (const Requirement& r : u.requires) { if (!req.empty()) req += " · "; req += std::string(kShort[idx(r.domain)]) + " " + std::to_string(r.level); }
            dl->AddText(fontSmall, 11.f, {p0.x + 8, p1.y - 15}, st == 2 ? IM_COL32(150, 240, 150, 255) : st == 1 ? IM_COL32(250, 205, 110, 255) : IM_COL32(150, 146, 138, 255), req.c_str());
            if (hovered && ImGui::IsMouseHoveringRect(p0, p1)) hoverIdx = (int)i;
        }
        ImGui::Dummy({totalW, totalH});
        if (hoverIdx >= 0) tooltip(ks, hoverIdx, s);
        ImGui::EndChild();
    }

    void tooltip(const KnowledgeSystem& ks, int i, const Sim&) {
        const UnlockDef& u = ks.config().unlocks[i];
        const int st = ks.state(selected_, i);
        ImGui::BeginTooltip();
        ImGui::TextColored(st == 2 ? ImVec4(0.5f, 1, 0.5f, 1) : ImVec4(1, 0.85f, 0.45f, 1), "%s", u.name.c_str());
        ImGui::TextDisabled("%s • mở: %s", kindName(u.kind), u.target.c_str());
        if (!u.desc.empty()) ImGui::TextUnformatted(u.desc.c_str());
        ImGui::Separator();
        for (const Requirement& r : u.requires) {
            const int have = ks.level(selected_, r.domain);
            ImGui::TextColored(have >= r.level ? ImVec4(0.5f, 1, 0.5f, 1) : ImVec4(1, 0.5f, 0.45f, 1), "%s %d/%d", ks.config().domains[idx(r.domain)].name.c_str(), have, r.level);
        }
        for (const std::string& a : u.requiresUnlocks) {
            const bool ok = ks.unlocked(selected_, a);
            const UnlockDef* au = ks.config().findUnlock(a);
            ImGui::TextColored(ok ? ImVec4(0.5f, 1, 0.5f, 1) : ImVec4(1, 0.5f, 0.45f, 1), "Cần mở: %s", au ? au->name.c_str() : a.c_str());
        }
        for (const Missing& m : ks.missing(selected_, u.id))
            if (m.what == "Dân" || m.what == "Trí tuệ") ImGui::TextColored({1, 0.5f, 0.45f, 1}, "%s %d/%d", m.what.c_str(), m.have, m.need);
        for (const auto& [k, v] : u.modifiers) ImGui::TextColored({0.7f, 0.85f, 1, 1}, "Hiệu ứng: %s %+.0f%%", k.c_str(), v * 100);
        ImGui::EndTooltip();
    }

    void drawLog(const KnowledgeSystem& ks, const Sim&) {
        ImGui::SeparatorText("Nhật ký tri thức");
        ImGui::BeginChild("##knowledgeLog", {0, 0}, false);
        int shown = 0;
        const auto& ev = ks.events();
        for (auto it = ev.rbegin(); it != ev.rend() && shown < 40; ++it) {
            if (it->civ != selected_ && it->civ != 0) continue;
            ImGui::TextColored(eventColor(it->type), "Năm %d: %s", it->year, it->text.c_str());
            shown++;
        }
        if (!shown) ImGui::TextDisabled("(chưa có sự kiện)");
        ImGui::EndChild();
    }
};
WB_REGISTER_PANEL(KnowledgePanel, false)

}  // namespace wb
