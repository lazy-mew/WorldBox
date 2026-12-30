#include <cstdio>

#include "imgui-SFML.h"
#include "imgui.h"
#include "ui/Panel.hpp"
#include "ui/WorldSetup.hpp"
#include "ui/WoodSkin.hpp"
#include "systems/CivSystem.hpp"
#include "systems/SettlementSystem.hpp"

namespace wb {
namespace {
static ImVec4 col(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }
void civDetail(Sim& s, HudState& st, CameraCtrl& cam, const HudAssets& assets);
void popChart(const Sim& s);

void statsWindow(Sim& s, HudState& st, CameraCtrl& cam, const HudAssets& assets, bool& visible) {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x - 570, 46), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(560, 540), ImGuiCond_FirstUseEver);
    wood::begin("Thống kê thế giới", &visible);
    if (ImGui::BeginTabBar("##tabs")) {
        if (ImGui::BeginTabItem("Vương quốc")) {
            if (ImGui::BeginTable("civs", 6, ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_Resizable, ImVec2(0, 190))) {
                ImGui::TableSetupColumn("Tên", ImGuiTableColumnFlags_WidthStretch, 4.0f);
                ImGui::TableSetupColumn("Dân", ImGuiTableColumnFlags_WidthFixed, 38); ImGui::TableSetupColumn("Lính", ImGuiTableColumnFlags_WidthFixed, 38); ImGui::TableSetupColumn("Kỷ", ImGuiTableColumnFlags_WidthFixed, 28); ImGui::TableSetupColumn("Chế độ", ImGuiTableColumnFlags_WidthStretch, 2.2f); ImGui::TableSetupColumn("Ổn", ImGuiTableColumnFlags_WidthFixed, 32);
                ImGui::TableHeadersRow();
                for (const Civ& c : s.civs) {
                    if (!c.alive) continue;
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::PushStyleColor(ImGuiCol_Text, col(c.color.r, c.color.g, c.color.b));
                    char lbl[96]; std::snprintf(lbl, sizeof(lbl), "%s##%d", s.civName(c.id).c_str(), c.id);
                    if (ImGui::Selectable(lbl, st.selectedCiv == c.id, ImGuiSelectableFlags_SpanAllColumns)) st.selectedCiv = c.id;
                    ImGui::PopStyleColor();
                    ImGui::TableSetColumnIndex(1); ImGui::Text("%d", c.pop);
                    ImGui::TableSetColumnIndex(2); ImGui::Text("%d", c.soldiers);
                    ImGui::TableSetColumnIndex(3); ImGui::Text("%d", c.era);
                    ImGui::TableSetColumnIndex(4); ImGui::TextUnformatted(s.cfg.govs[c.gov].name.c_str());
                    ImGui::TableSetColumnIndex(5); ImGui::Text("%.0f", c.stability);
                }
                ImGui::EndTable();
            }
            civDetail(s, st, cam, assets);
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Dân số")) { popChart(s); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Hệ thống")) {
            ImGui::Checkbox("Tộc biến mất được du mục mới thay thế", &s.autoRenew);
            ImGui::Separator();
            ImGui::Text("Hiển thị");
            ImGui::Checkbox("Lãnh thổ", &st.opt.territory); ImGui::SameLine();
            ImGui::Checkbox("Cư dân", &st.opt.agents);
            ImGui::Checkbox("Tài nguyên & cây", &st.opt.resources); ImGui::SameLine();
            ImGui::Checkbox("Công trình", &st.opt.buildings);
            ImGui::Checkbox("Hải lưu (mũi tên dòng chảy)", &st.opt.currents);
            ImGui::Checkbox("Tên khu định cư và ranh giới", &st.opt.settlements);
            ImGui::Separator();
            ImGui::Text("Thế giới mới");
            drawWorldSetupOptions(st, s.cfg);
            if (ImGui::Button("Tạo thế giới mới", ImVec2(-1, 0))) st.reqNewWorld = true;
            if (ImGui::Button("Rải thêm dân ngẫu nhiên", ImVec2(-1, 0))) st.reqSpawn = true;
            ImGui::Separator();
            if (ImGui::Button("Lưu (F5)", ImVec2(205, 0))) st.reqSave = true;
            ImGui::SameLine();
            if (ImGui::Button("Tải (F9)", ImVec2(-1, 0))) st.reqLoad = true;
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    ImGui::End();
}

void civDetail(Sim& s, HudState& st, CameraCtrl& cam, const HudAssets& assets) {
    const Civ* c = s.civ(st.selectedCiv);
    if (!c || !c->alive) { ImGui::TextDisabled("Chọn một vương quốc ở bảng trên."); return; }
    const Config& cfg = s.cfg;
    ImGui::Separator();
    ImGui::TextColored(col(c->color.r, c->color.g, c->color.b), "%s", s.civName(c->id).c_str());
    ImGui::SameLine();
    if (c->capital >= 0 && ImGui::SmallButton("Tới thủ đô")) { cam.center = {(float)(c->capital % s.map.w), (float)(c->capital / s.map.w)}; cam.tilePx = std::max(cam.tilePx, 10.f); }
    ImGui::Text("%s • Lãnh đạo thông minh: %.0f%% (%s)", cfg.govs[c->gov].name.c_str(), c->intel * 100, c->intel >= 0.55f ? "Flow Field" : "đi thẳng/tham lam");
    ImGui::Text("Dân %d (trưởng thành %d, lính %d, nghiên cứu %d) • Chỗ ở %d", c->pop, c->adults, c->soldiers, c->scholars, c->capacity);
    ImGui::Text("Lương thực %.0f (%+.2f/s)%s • Ổn định %.0f", c->food, c->foodRate, c->starving ? " ĐÓI!" : "", c->stability);
    ImGui::Text("%s • Trang bị: %s", cfg.eras[c->era].name.c_str(), cfg.eras[c->equipTier].name.c_str());
    if (c->era < kEraCount - 1) {
        const EraDef& ne = cfg.eras[c->era + 1];
        float frac = ne.points > 0 ? c->research / ne.points : 1;
        char ov[96]; std::snprintf(ov, sizeof(ov), "%.0f / %.0f (%.1f/s)", c->research, ne.points, c->researchRate);
        ImGui::ProgressBar(frac, ImVec2(-1, 0), ov);
        bool disc = c->discovered & (1 << ne.material);
        ImGui::TextDisabled("→ %s: %s%s%s", ne.name.c_str(), disc ? "đã tìm thấy " : "CHƯA tìm thấy ", kResNames[ne.material],
                            c->buildResearch >= ne.needRate ? "" : " • cần thêm công trình nghiên cứu");
    } else ImGui::TextColored(col(120, 220, 255), "Đã đạt đỉnh công nghệ Titanium");
    if (c->equipTier < c->era && c->craftRate > 0) ImGui::TextDisabled("Đang chế tạo trang bị: %.0f%%", c->craft / (20.f + 4.f * c->era) * 100);
    ImGui::Text("Kho:");
    for (int r = R_WOOD; r < R_COUNT; r++) { ImGui::SameLine(); ImGui::Text("%s %.0f", kResNames[r], c->stock[r]); if (r == R_STONE || r == R_DIAMOND) ImGui::NewLine(); }
    if (ImGui::TreeNode("Vua, tướng và tình hình")) {
        int target = c->atWar && c->warEnemy && s.civ(c->warEnemy) && s.civ(c->warEnemy)->alive ? c->warEnemy : 0;
        if (!target) {
            int worstRelation = -45;
            for (const Civ& other : s.civs) {
                if (!other.alive || other.id == c->id) continue;
                if (s.rel[c->id][other.id] < worstRelation) { target = other.id; worstRelation = s.rel[c->id][other.id]; }
            }
        }
        Rng nameRng(s.seed ^ (static_cast<uint64_t>(c->id) << 48) ^
                    (static_cast<uint64_t>(static_cast<uint32_t>(c->foundedYear)) << 16));
        const std::string rulerName = civsys::genName(nameRng, c->race);
        const std::string generalName = civsys::genName(nameRng, c->race);
        const bool unrest = c->stability < 35.f;
        const int rulerMood = c->atWar ? 14 : unrest ? 1 : 0;
        const int generalMood = c->atWar ? 12 : unrest ? 16 : 18;
        const std::string rulerPlan = c->atWar && target ? "Đang chiến tranh với " + s.civName(target) :
            unrest ? "Đối phó nguy cơ ly khai tại các khu định cư" :
            target ? "Âm mưu xâm lược " + s.civName(target) :
            "Củng cố vương quốc";
        const std::string generalPlan = c->atWar ? "Điều quân tới chiến trường" :
            unrest ? "Theo dõi các làng có nguy cơ ly khai" :
            "Bảo vệ thủ đô";
        const IconImage ruler = assets.icon({"king", 0, c->race});
        const IconImage general = assets.icon({"king", 1, c->race});
        const IconImage rulerEmotion = assets.icon({"emotion", rulerMood % 6, rulerMood / 6});
        const IconImage generalEmotion = assets.icon({"emotion", generalMood % 6, generalMood / 6});
        auto leaderRow = [&](const char* title, const std::string& name, const std::string& plan,
                             const IconImage& portrait, const IconImage& mood) {
            if (portrait.valid()) { ImGui::Image(portrait.tex, ImVec2(38, 42), portrait.uv0, portrait.uv1); ImGui::SameLine(); }
            ImGui::BeginGroup();
            ImGui::Text("%s %s", title, name.c_str());
            if (mood.valid()) { ImGui::Image(mood.tex, ImVec2(19, 19), mood.uv0, mood.uv1); ImGui::SameLine(); }
            ImGui::TextWrapped("%s", plan.c_str());
            ImGui::EndGroup();
        };
        leaderRow("Vua/Thủ lĩnh", rulerName, rulerPlan, ruler, rulerEmotion);
        leaderRow("Tướng", generalName, generalPlan, general, generalEmotion);
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Làng, thành phố và quân đội")) {
        const std::vector<settlements::Settlement> towns = settlements::collect(s, c->id);
        for (const settlements::Settlement& town : towns) {
            const char* type = town.capital ? "Thủ đô" : town.population >= 25 ? "Thành phố" : "Làng";
            ImGui::PushID(town.anchorTile);
            ImGui::Text("%s %s • dân %d • quân %d", type, town.name.c_str(), town.population, town.soldiers);
            ImGui::SameLine();
            if (ImGui::SmallButton("Quan sát")) {
                cam.center = {static_cast<float>(town.centerTile % s.map.w), static_cast<float>(town.centerTile / s.map.w)};
                cam.tilePx = std::max(cam.tilePx, 10.f);
            }
            ImGui::PopID();
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNode("Công trình")) {
        for (int t = 1; t < BLD_COUNT; ++t) {
            if (!c->bcount[t]) continue;
            char typeLabel[128];
            std::snprintf(typeLabel, sizeof(typeLabel), "%s: %d", cfg.blds[t].name.c_str(), c->bcount[t]);
            if (!ImGui::TreeNode(typeLabel)) continue;
            for (int bi = 0; bi < static_cast<int>(s.blds.size()); ++bi) {
                const Building& building = s.blds[bi];
                if (!building.alive || building.civ != c->id || building.type != t) continue;
                ImGui::PushID(bi);
                ImGui::Text("%s (%d, %d)", building.done ? "Hoàn thành" : "Đang xây",
                            building.tile % s.map.w, building.tile / s.map.w);
                ImGui::SameLine();
                if (ImGui::SmallButton("Đi tới")) {
                    st.selectedBuilding = bi;
                    cam.center = {static_cast<float>(building.tile % s.map.w), static_cast<float>(building.tile / s.map.w)};
                    cam.tilePx = std::max(cam.tilePx, 10.f);
                }
                ImGui::PopID();
            }
            ImGui::TreePop();
        }
        ImGui::TreePop();
    }
    if (ImGui::TreeNodeEx("Quan hệ", ImGuiTreeNodeFlags_DefaultOpen)) {
        for (const Civ& o : s.civs) {
            if (!o.alive || o.id == c->id) continue;
            int r = s.rel[c->id][o.id];
            bool w = s.war[c->id][o.id];
            ImGui::TextColored(col(o.color.r, o.color.g, o.color.b), "%s", s.civName(o.id).c_str());
            ImGui::SameLine(250);
            ImGui::TextColored(w ? col(255, 80, 80) : r > 50 ? col(110, 230, 120) : r < -50 ? col(255, 150, 90) : col(200, 200, 200), "%+d%s", r, w ? " CHIẾN TRANH" : "");
        }
        ImGui::TreePop();
    }
}

void popChart(const Sim& s) {
    ImVec2 size(ImGui::GetContentRegionAvail().x, 180);
    ImVec2 p0 = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + size.x, p0.y + size.y), IM_COL32(10, 12, 18, 255));
    const auto& H = s.popHist;
    if (H.size() >= 2) {
        int mx = 10;
        for (const auto& h : H) for (int r = 0; r < RACE_COUNT; r++) mx = std::max(mx, h.race[r]);
        for (int r = 0; r < RACE_COUNT; r++) {
            const RGB& c = s.cfg.races[r].color;
            std::vector<ImVec2> pts;
            for (size_t i = 0; i < H.size(); i++)
                pts.push_back(ImVec2(p0.x + size.x * i / (float)(H.size() - 1), p0.y + size.y - 4 - (size.y - 8) * H[i].race[r] / (float)mx));
            dl->AddPolyline(pts.data(), (int)pts.size(), IM_COL32(c.r, c.g, c.b, 255), 0, 2.0f);
        }
        char buf[32]; std::snprintf(buf, sizeof(buf), "max %d", mx);
        dl->AddText(ImVec2(p0.x + 4, p0.y + 2), IM_COL32(180, 180, 180, 255), buf);
    }
    ImGui::Dummy(size);
    for (int r = 0; r < RACE_COUNT; r++) {
        const RGB& c = s.cfg.races[r].color;
        int n = H.empty() ? 0 : H.back().race[r];
        ImGui::TextColored(col(c.r, c.g, c.b), "■ %s: %d", s.cfg.races[r].name.c_str(), n);
        if (r % 2 == 0) ImGui::SameLine(200);
    }
    ImGui::Text("Sinh trong năm: %d • Chết: %d", s.birthsThisYear, s.deathsThisYear);
}

}  // namespace

class StatsPanel : public IPanel {
public:
    const char* key() const override { return "stats"; }
    const char* label() const override { return "Thống kê"; }
    int iconIndex() const override { return HudAssets::IconStats; }
    int order() const override { return 10; }
    void draw(HudContext& c) override { statsWindow(c.sim, c.st, c.cam, c.assets, visible); }
};
WB_REGISTER_PANEL(StatsPanel, false)

}  // namespace wb
