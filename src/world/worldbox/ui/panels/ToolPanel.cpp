// Bảng công cụ của Chúa: nền bar.png, mỗi ô vuông là một quyền năng (icon hoặc chữ trắng nếu chưa có ảnh).
#include <algorithm>
#include <cstring>

#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WoodSkin.hpp"

namespace wb {
namespace {

struct Item {
    IGodTool* tool;
    int variant;              // -1: công cụ không có biến thể
    std::string label;
    IconRef icon;
};

std::vector<Item> itemsOf(ToolGroup g) {
    std::vector<Item> out;
    for (IGodTool* t : ToolRegistry::instance().group(g)) {
        const ToolInfo& in = t->info();
        if (in.variants.empty()) out.push_back({t, -1, in.label, in.icon});
        else for (int v = 0; v < (int)in.variants.size(); v++) out.push_back({t, v, in.variants[v].label, in.variants[v].icon});
    }
    if ((int)out.size() > wood::kSlotsPerPage) out.resize(wood::kSlotsPerPage);
    return out;
}

// chia nhãn thành tối đa 2 dòng tại khoảng trắng gần giữa nhất
std::vector<std::string> wrap2(const std::string& s, ImFont* f, float size, float maxW) {
    auto width = [&](const std::string& t) { return f->CalcTextSizeA(size, 1e9f, 0.f, t.c_str()).x; };
    if (width(s) <= maxW) return {s};
    size_t best = std::string::npos; float bd = 1e9f;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == ' ') { float d = std::abs((float)i - s.size() / 2.f); if (d < bd) { bd = d; best = i; } }
    if (best == std::string::npos) return {s};
    return {s.substr(0, best), s.substr(best + 1)};
}

const char* kTabNames[(int)ToolGroup::Count] = {"Chúa", "Đất", "Biến", "Tộc", "Thú", "Xây", "Nâng"};

}  // namespace

class ToolPanel : public IPanel {
public:
    const char* key() const override { return "tools"; }
    const char* label() const override { return "Công cụ"; }
    int iconIndex() const override { return HudAssets::IconTools; }
    int order() const override { return 0; }

    void draw(HudContext& c) override {
        const float W = 360.f, H = W * wood::kSrcH / wood::kSrcW;
        const float x = 10.f, tabY = 44.f, panelY = tabY + 32.f;
        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                       ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar;
        syncPageToTool(c);

        // ---- dải tab (mỗi nhóm công cụ là một trang)
        ImGui::SetNextWindowPos({x, tabY}); ImGui::SetNextWindowSize({W, 30});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0}); ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {2, 0});
        ImGui::Begin("##toolTabs", nullptr, flags);
        const int n = (int)ToolGroup::Count;
        for (int g = 0; g < n; g++) {
            if (g) ImGui::SameLine();
            if (wood::button(c.assets, kTabNames[g], {W / n - 2, 30}, page_ == g, ToolRegistry::groupName((ToolGroup)g))) page_ = g;
        }
        ImGui::End();

        // ---- bảng ô vuông
        ImGui::SetNextWindowPos({x, panelY}); ImGui::SetNextWindowSize({W, H});
        ImGui::Begin("##toolPanel", nullptr, flags);
        ImGui::PopStyleVar(2);
        wood::Layout L{{x, panelY}, {W, H}};
        ImDrawList* dl = ImGui::GetWindowDrawList();
        wood::drawPanelBackground(dl, c.assets, L);
        // tiêu đề trên bảng tên
        std::string title = ToolRegistry::groupName((ToolGroup)page_);
        for (auto& ch : title) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);   // chữ thường ASCII -> hoa (UTF-8 giữ nguyên)
        ImFont* smallFont = c.assets.fontSmall ? c.assets.fontSmall : ImGui::GetFont();
        const float tsz = 13.f;
        const ImVec2 tw = smallFont->CalcTextSizeA(tsz, 1e9f, 0, title.c_str());
        ImVec2 tc = L.at(wood::kTitleCx, wood::kTitleCy);
        wood::textShadow(dl, smallFont, tsz, {tc.x - tw.x * 0.5f, tc.y - tw.y * 0.5f}, IM_COL32(255, 224, 150, 255), title.c_str());

        const std::vector<Item> items = itemsOf((ToolGroup)page_);
        const float sc = L.scale();
        for (int i = 0; i < (int)items.size(); i++) {
            const Item& it = items[i];
            ImVec2 p0, p1; L.slot(i, p0, p1);
            const float fr = wood::kFrame * sc;
            ImVec2 f0{p0.x - fr, p0.y - fr}, f1{p1.x + fr, p1.y + fr};
            const bool selected = c.tool.tool == it.tool->info().id && (it.variant < 0 || c.tool.variant == it.variant);
            ImGui::SetCursorScreenPos(f0);
            ImGui::PushID(i);
            const bool clicked = ImGui::InvisibleButton("##slot", {f1.x - f0.x, f1.y - f0.y});
            const bool hov = ImGui::IsItemHovered();
            ImGui::PopID();

            IconImage ic = c.assets.icon(it.icon);
            if (!ic.valid()) {   // ô không có sprite trong bảng chung -> dùng icon riêng
                const std::string id = it.tool->info().id;
                ic = c.assets.fileIcon(it.variant >= 0 ? id + "_" + std::to_string(it.variant) : id);
            }
            const float sz = p1.x - p0.x;
            if (ic.valid()) {
                const bool framed = it.icon.sheet && std::strcmp(it.icon.sheet, "tools") == 0;   // icon tools đã có viền gỗ riêng
                const float box = framed ? sz + 2 * fr : sz * 0.94f;
                float w = box, h = box;
                if (ic.aspect > 1) h = box / ic.aspect; else w = box * ic.aspect;
                ImVec2 ctr{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
                dl->AddImage(ic.tex, {ctr.x - w / 2, ctr.y - h / 2}, {ctr.x + w / 2, ctr.y + h / 2}, ic.uv0, ic.uv1,
                             hov ? IM_COL32(255, 255, 255, 255) : IM_COL32(235, 235, 235, 255));
            } else {
                const float fs = 12.f;
                auto lines = wrap2(it.label, smallFont, fs, sz - 4);
                const float lh = fs + 1;
                float y0 = (p0.y + p1.y) * 0.5f - lines.size() * lh * 0.5f;
                for (const std::string& ln : lines) {
                    ImVec2 t = smallFont->CalcTextSizeA(fs, 1e9f, 0, ln.c_str());
                    wood::textShadow(dl, smallFont, fs, {(p0.x + p1.x - t.x) * 0.5f, y0}, IM_COL32(255, 255, 255, 255), ln.c_str());
                    y0 += lh;
                }
                if (hov) dl->AddRectFilled(p0, p1, IM_COL32(255, 255, 255, 30));
            }
            if (selected) {
                dl->AddRect(f0, f1, IM_COL32(255, 210, 70, 255), 3.f, 0, 2.5f);
                dl->AddRectFilled(p0, p1, IM_COL32(255, 210, 70, 30));
            }
            if (hov) {
                ImGui::BeginTooltip();
                ImGui::TextUnformatted(it.label.c_str());
                const std::string& hint = it.tool->info().hint;
                if (!hint.empty()) ImGui::TextDisabled("%s", hint.c_str());
                ImGui::EndTooltip();
            }
            if (clicked) choose(c, it);
        }
        ImGui::End();

        // ---- cỡ cọ + trạng thái
        IGodTool* cur = ToolRegistry::instance().find(c.tool.tool);
        ImGui::SetNextWindowPos({x, panelY + H + 4}); ImGui::SetNextWindowSize({W, 74});
        ImGui::Begin("##toolInfo", nullptr, flags);
        ImVec2 q0 = ImGui::GetWindowPos(), q1{q0.x + W, q0.y + 74};
        const auto& uw = c.assets.uiWindow();
        if (uw.valid()) wood::nineSlice(ImGui::GetWindowDrawList(), uw, 0, 0, (float)uw.w, (float)uw.h, 24.f, q0, q1, 12.f);
        else wood::drawFrame(ImGui::GetWindowDrawList(), c.assets, q0, q1, IM_COL32(220, 210, 195, 255), 10.f);
        ImGui::SetCursorScreenPos({q0.x + 12, q0.y + 8});
        if (cur) {
            const ToolInfo& in = cur->info();
            std::string name = in.label;
            if (!in.variants.empty() && c.tool.variant < (int)in.variants.size()) name += ": " + in.variants[c.tool.variant].label;
            ImGui::TextColored({1, 0.87f, 0.55f, 1}, "%s", name.c_str());
            if (in.usesBrush) {
                ImGui::SetCursorScreenPos({q0.x + 12, q0.y + 30});
                ImGui::Text("Cỡ cọ"); ImGui::SameLine();
                ImGui::SetNextItemWidth(W - 90);
                ImGui::SliderInt("##brush", &c.tool.brush, 1, 14);
            }
            const std::string st = cur->status();
            if (!st.empty()) { ImGui::SetCursorScreenPos({q0.x + 12, q0.y + 52}); ImGui::TextColored({0.6f, 0.95f, 0.6f, 1}, "%s", st.c_str()); }
        }
        ImGui::End();
    }

private:
    int page_ = 0;
    std::string lastTool_;

    // khi công cụ được chọn từ nơi khác (phím tắt, Esc...), nhảy tới trang chứa nó
    void syncPageToTool(HudContext& c) {
        if (c.tool.tool == lastTool_) return;
        lastTool_ = c.tool.tool;
        if (IGodTool* t = ToolRegistry::instance().find(c.tool.tool)) page_ = (int)t->info().group;
    }
    void choose(HudContext& c, const Item& it) {
        const ToolInfo& in = it.tool->info();
        c.tool.tool = in.id; lastTool_ = in.id;
        if (it.variant >= 0) {
            c.tool.variant = it.variant;
            if (in.group == ToolGroup::Creature) c.tool.race = it.variant;
        } else c.tool.variant = 0;
        if (in.instant) c.st.reqInstantTool = in.id;
    }
};
WB_REGISTER_PANEL(ToolPanel, true)

}  // namespace wb
