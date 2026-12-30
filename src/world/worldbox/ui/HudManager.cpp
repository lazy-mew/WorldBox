#include "ui/HudManager.hpp"

#include <algorithm>
#include <cstdio>
#include <iterator>

#include "imgui-SFML.h"
#include "imgui.h"
#include "systems/SettlementSystem.hpp"
#include "ui/WorldSetup.hpp"
#include "ui/WoodSkin.hpp"

int isCityPopulation = 250;
int isCitySoldiers = 40;
int isCityBuildings = 15;

namespace wb {

static ImVec4 col(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) { return ImVec4(r / 255.f, g / 255.f, b / 255.f, a / 255.f); }

bool HudManager::init(sf::RenderWindow& w, const std::string& fontPath, const std::string& sourcesDir) {
    if (!ImGui::SFML::Init(w, false)) return false;
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.Fonts->Clear();
    // tiếng Việt + vài ký hiệu dùng trong giao diện (• → ■ ε)
    static ImVector<ImWchar> ranges;
    ImFontGlyphRangesBuilder builder;
    builder.AddRanges(io.Fonts->GetGlyphRangesVietnamese());
    builder.AddText("•→■▶◀ε×≥≤");
    builder.BuildRanges(&ranges);
    ImFont* f = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 16.0f, nullptr, ranges.Data);
    if (!f) io.Fonts->AddFontDefault();
    assets_.fontSmall = io.Fonts->AddFontFromFileTTF(fontPath.c_str(), 13.0f, nullptr, ranges.Data);
    if (!ImGui::SFML::UpdateFontTexture()) return false;
    assets_.load(sourcesDir);
    wood::setAssets(&assets_);
    ImGui::StyleColorsDark();
    ImGuiStyle& sty = ImGui::GetStyle();
    sty.WindowRounding = 6; sty.FrameRounding = 4; sty.WindowBorderSize = 1;
    sty.Colors[ImGuiCol_WindowBg] = ImVec4(0.09f, 0.075f, 0.06f, 0.94f);
    sty.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.30f, 0.20f, 0.10f, 1.f);
    sty.Colors[ImGuiCol_Border] = ImVec4(0.55f, 0.38f, 0.18f, 0.9f);
    sty.Colors[ImGuiCol_Button] = ImVec4(0.35f, 0.24f, 0.12f, 0.95f);
    sty.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.50f, 0.34f, 0.16f, 1.f);
    return true;
}

void HudManager::processEvent(sf::RenderWindow& w, const sf::Event& e) { ImGui::SFML::ProcessEvent(w, e); }
void HudManager::beginFrame(sf::RenderWindow& w, sf::Time dt) { ImGui::SFML::Update(w, dt); }
void HudManager::render(sf::RenderWindow& w) { ImGui::SFML::Render(w); }
void HudManager::shutdown(sf::RenderWindow& w) { ImGui::SFML::Shutdown(w); }
bool HudManager::wantMouse() const { return ImGui::GetIO().WantCaptureMouse; }
bool HudManager::wantKeyboard() const { return ImGui::GetIO().WantCaptureKeyboard; }

void HudManager::draw(HudContext& c) {
    if (c.st.showStartScreen) {
        startScreen(c);
        return;
    }
    topBar(c);
    agentLabels(c);
    settlementOverlay(c);
    std::vector<IPanel*> order;
    for (const auto& p : PanelRegistry::instance().all()) order.push_back(p.get());
    for (IPanel* p : order) if (p->visible) p->draw(c);
    HudState& st = c.st;
    if (st.toastT > 0) {
        st.toastT -= ImGui::GetIO().DeltaTime;
        ImGui::SetNextWindowPos(ImVec2(ImGui::GetIO().DisplaySize.x * 0.5f, 60), ImGuiCond_Always, ImVec2(0.5f, 0));
        wood::begin("##toast", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoInputs | ImGuiWindowFlags_NoSavedSettings);
        ImGui::TextColored({1.f, 0.93f, 0.7f, 1.f}, "%s", st.toast.c_str());
        ImGui::End();
    }
}

void HudManager::startScreen(HudContext& c) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, display, IM_COL32(8, 14, 22, 248));
    ImGui::SetNextWindowPos({display.x * 0.5f, display.y * 0.5f}, ImGuiCond_Always, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(620.f, display.x - 32.f), std::min(710.f, display.y - 32.f)}, ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {28.f, 24.f});
    ImGui::Begin("##worldSetup", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                 ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                 ImGuiWindowFlags_NoScrollbar);
    ImGui::TextColored(col(255, 220, 120), "WORLD BOX");
    ImGui::Separator();
    ImGui::TextWrapped("Tạo thế giới mới: chọn bản đồ, seed, kích thước và dân số ban đầu của từng tộc.");
    ImGui::Spacing();
    drawWorldSetupOptions(c.st, c.sim.cfg);
    ImGui::Spacing();
    if (ImGui::Button("Vào thế giới", {-1.f, 44.f})) {
        c.st.showStartScreen = false;
        c.st.paused = false;
        c.st.reqNewWorld = true;
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void HudManager::settlementOverlay(HudContext& c) {
    if (!c.st.opt.settlements || c.cam.tilePx < 2.0f) return;

    const Sim& s = c.sim;
    std::vector<settlements::Settlement> towns;
    for (const Civ& civ : s.civs) {
        if (!civ.alive) continue;
        std::vector<settlements::Settlement> own = settlements::collect(s, civ.id);
        towns.insert(towns.end(), std::make_move_iterator(own.begin()), std::make_move_iterator(own.end()));
    }
    if (towns.empty()) return;

    const sf::Vector2u win = c.cam.window();
    const ImVec2 screenCenter(win.x * 0.5f, win.y * 0.5f);
    const float px = c.cam.tilePx;
    auto toScreen = [&](float x, float y) {
        return ImVec2(screenCenter.x + (x - c.cam.center.x) * px,
                      screenCenter.y + (y - c.cam.center.y) * px);
    };

    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (px >= 2.5f) {
        int x0, y0, x1, y1;
        c.cam.visibleRect(x0, y0, x1, y1);
        const int stride = x1 - x0 + 2;
        std::vector<int> districts(static_cast<size_t>(stride) * (y1 - y0 + 2), -1);
        auto slot = [&](int x, int y) { return static_cast<size_t>(y - y0) * stride + (x - x0); };
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const int civId = s.map.at(x, y).ownerCivId;
                if (civId) districts[slot(x, y)] = settlements::atTile(s, civId, s.map.idx(x, y), towns);
            }
        const ImU32 border = IM_COL32(255, 255, 255, 255);
        const float thickness = std::clamp(px * 0.22f, 4.0f, 12.0f);
        for (int y = y0; y <= y1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const int id = districts[slot(x, y)];
                if (id < 0) continue;
                if (x < x1) {
                    const int other = districts[slot(x + 1, y)];
                    if (other >= 0 && other != id && towns[id].civId == towns[other].civId)
                        dl->AddLine(toScreen(x + 1.f, y), toScreen(x + 1.f, y + 1.f), border, thickness);
                }
                if (y < y1) {
                    const int other = districts[slot(x, y + 1)];
                    if (other >= 0 && other != id && towns[id].civId == towns[other].civId)
                        dl->AddLine(toScreen(x, y + 1.f), toScreen(x + 1.f, y + 1.f), border, thickness);
                }
            }
    }

    ImFont* font = assets_.fontSmall ? assets_.fontSmall : ImGui::GetFont();
    int labels = 0;
    for (const settlements::Settlement& town : towns) {
        if (labels >= 160 || town.centerTile < 0) break;
        const ImVec2 point = toScreen(town.centerTile % s.map.w + 0.5f, town.centerTile / s.map.w + 0.5f);
        if (point.x < -90 || point.y < -50 || point.x > win.x + 90 || point.y > win.y + 50) continue;
        const Civ* civ = s.civ(town.civId);
        if (!civ) continue;

        const bool isCity = town.population >= isCityPopulation &&
                            town.soldiers >= isCitySoldiers &&
                            static_cast<int>(town.buildings.size()) >= isCityBuildings;
        const char* type = town.capital ? "Thủ đô" : isCity ? "Thành phố" : "Làng";
        const std::string name = std::string(type) + " " + town.name;
        const std::string detail = "Dân " + std::to_string(town.population) + " • Quân " + std::to_string(town.soldiers);
        const ImVec2 nameSize = font->CalcTextSizeA(13.f, 1e9f, 0, name.c_str());
        const ImVec2 detailSize = font->CalcTextSizeA(11.f, 1e9f, 0, detail.c_str());
        const float width = std::max(nameSize.x, detailSize.x) + 12.f;
        const float height = nameSize.y + detailSize.y + 8.f;
        const ImVec2 topLeft(point.x - width * 0.5f, point.y - height - 4.f);
        dl->AddRectFilled(topLeft, ImVec2(topLeft.x + width, topLeft.y + height), IM_COL32(20, 17, 14, 220), 4.f);
        dl->AddRect(topLeft, ImVec2(topLeft.x + width, topLeft.y + height),
                    IM_COL32(civ->color.r, civ->color.g, civ->color.b, 230), 4.f, 0, 1.f);
        dl->AddText(font, 13.f, ImVec2(topLeft.x + 6.f, topLeft.y + 2.f),
                    IM_COL32(civ->color.r, civ->color.g, civ->color.b, 255), name.c_str());
        dl->AddText(font, 11.f, ImVec2(topLeft.x + 6.f, topLeft.y + 4.f + nameSize.y),
                    IM_COL32(235, 225, 205, 255), detail.c_str());

        if (town.capital) {
            const IconImage portrait = assets_.icon({"king", 0, civ->race});
            if (portrait.valid())
                dl->AddImage(portrait.tex, ImVec2(point.x - 9.f, point.y - 9.f),
                             ImVec2(point.x + 9.f, point.y + 9.f), portrait.uv0, portrait.uv1);
        }
        ++labels;
    }
}

// Tên agent-RL nổi trên đầu, vòng sáng quanh agent để Chúa luôn nhìn thấy.
void HudManager::agentLabels(HudContext& c) {
    const Sim& s = c.sim;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    const sf::Vector2u win = c.cam.window();
    const float t = (float)ImGui::GetTime();
    ImFont* smallFont = assets_.fontSmall ? assets_.fontSmall : ImGui::GetFont();
    for (size_t i = 0; i < s.ag.size(); i++) {
        if (!(s.ag.flags[i] & F_RL_CONTROLLED) || !s.ag.controllerId[i]) continue;
        const float sx = (s.ag.x[i] - c.cam.center.x) * c.cam.tilePx + win.x * 0.5f;
        const float sy = (s.ag.y[i] - c.cam.center.y) * c.cam.tilePx + win.y * 0.5f;
        if (sx < -50 || sy < -50 || sx > win.x + 50 || sy > win.y + 50) continue;
        const float r = std::max(9.f, c.cam.tilePx * 0.9f) + 2.f * std::sin(t * 4.f);
        const auto& mk = assets_.agentMarker();
        if (mk.valid()) dl->AddImage(mk.tex, {sx - r * 1.15f, sy - r * 1.15f}, {sx + r * 1.15f, sy + r * 1.15f});
        else dl->AddCircle({sx, sy}, r, IM_COL32(255, 230, 90, 230), 24, 2.f);
        const std::string& name = i < s.ag.customName.size() && !s.ag.customName[i].empty() ? s.ag.customName[i] : std::string("Agent");
        const ImVec2 ts = smallFont->CalcTextSizeA(13.f, 1e9f, 0, name.c_str());
        const auto& np = assets_.uiNameplate();
        if (np.valid()) wood::nineSlice(dl, np, 0, 0, (float)np.w, (float)np.h, 8.f, {sx - ts.x / 2 - 8, sy - r - ts.y - 9}, {sx + ts.x / 2 + 8, sy - r - 1}, 5.f);
        else dl->AddRectFilled({sx - ts.x / 2 - 4, sy - r - ts.y - 6}, {sx + ts.x / 2 + 4, sy - r - 2}, IM_COL32(0, 0, 0, 160), 3.f);
        dl->AddText(smallFont, 13.f, {sx - ts.x / 2, sy - r - ts.y - 4}, IM_COL32(255, 235, 140, 255), name.c_str());
    }
}

// ---------------------------------------------------------------------------- thanh trên (nút khung gỗ)
void HudManager::topBar(HudContext& c) {
    Sim& s = c.sim; HudState& st = c.st;
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImVec2(io.DisplaySize.x, 40));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {6, 4});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {3, 0});
    ImGui::Begin("##top", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoBackground);
    ImGui::PopStyleVar(2);
    {
        const auto& tb = assets_.uiTopbar();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        if (tb.valid()) wood::nineSlice(dl, tb, 0, 0, (float)tb.w, (float)tb.h, 8.f, {0, 0}, {io.DisplaySize.x, 40.f}, 4.f);
        else dl->AddRectFilled({0, 0}, {io.DisplaySize.x, 40.f}, IM_COL32(40, 28, 18, 240));
    }
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(col(255, 220, 120), "Năm %d", s.year());
    int wars = 0;
    for (const Civ& a : s.civs) for (const Civ& b : s.civs) if (a.alive && b.alive && a.id < b.id && s.war[a.id][b.id]) wars++;
    ImGui::SameLine(); ImGui::Text("| Dân %d | Nước %d | Chiến tranh", s.totalPop(), s.aliveCivs());
    ImGui::SameLine(0, 4); ImGui::TextColored(wars ? col(255, 90, 90) : col(160, 160, 160), "%d", wars);
    ImGui::SameLine(0, 10);
    const ImVec2 bs{0, 30};
    if (wood::button(assets_, st.paused ? "Tiếp tục" : "Tạm dừng", {st.paused ? 84.f : 82.f, 30}, st.paused, "Phím Space")) st.paused = !st.paused;
    static const float speeds[] = {0.5f, 1, 2, 5, 10, 20};
    for (float sp : speeds) {
        ImGui::SameLine();
        char lbl[16]; std::snprintf(lbl, sizeof(lbl), sp < 1 ? "%.1fx" : "%.0fx", sp);
        if (wood::button(assets_, lbl, {sp < 1 ? 40.f : 34.f, 30}, !st.paused && st.speed == sp)) { st.speed = sp; st.paused = false; }
    }
    ImGui::SameLine(0, 8); ImGui::TextDisabled("FPS %.0f", st.fps);
    std::vector<IPanel*> ps;
    for (const auto& p : PanelRegistry::instance().all()) if (p->showInTopBar()) ps.push_back(p.get());
    std::stable_sort(ps.begin(), ps.end(), [](IPanel* a, IPanel* b) { return a->order() < b->order(); });
    // màn hình hẹp: nút chỉ có icon (rê chuột để xem tên)
    const bool compact = io.DisplaySize.x < 1500.f;
    for (IPanel* p : ps) {
        ImGui::SameLine(0, p == ps.front() ? 10.f : 3.f);
        const bool iconOnly = compact && p->iconIndex() >= 0;
        const float w = iconOnly ? 42.f : ImGui::CalcTextSize(p->label()).x + 22.f + (p->iconIndex() >= 0 ? 26.f : 0.f);
        const std::string lbl = iconOnly ? std::string("##") + p->key() : std::string(p->label());
        if (wood::button(assets_, lbl.c_str(), {w, 32}, p->visible, p->label(), p->iconIndex())) p->visible = !p->visible;
    }
    ImGui::SameLine(0, 3);
    if (wood::button(assets_, compact ? "##currents" : "Hải lưu", {compact ? 42.f : 96.f, 32}, st.opt.currents, "Hiện mũi tên hải lưu [C]", HudAssets::IconCurrents)) st.opt.currents = !st.opt.currents;
    (void)bs;
    ImGui::End();
}

// ---------------------------------------------------------------------------- tooltip
void HudManager::tileTooltip(const Sim& s, int tx, int ty) {
    if (!s.map.in(tx, ty)) return;
    const Tile& t = s.map.at(tx, ty);
    ImGui::BeginTooltip();
    ImGui::Text("(%d, %d) • độ cao %d", tx, ty, t.height);
    ImGui::Text("%s%s%s", kBiomeNames[t.biome], t.height >= -5 && t.height < 0 ? " (nông)" : (t.height < -5 ? " (sâu - cần thuyền)" : ""),
                t.resource ? (std::string(" • ") + kResNames[t.resource] + " " + std::to_string(t.resourceHp)).c_str() : "");
    if (t.height < 0) {
        const Flow f = s.currents.flow(tx + 0.5f, ty + 0.5f, s.time);
        const float m = std::sqrt(f.x * f.x + f.y * f.y);
        if (m > 0.05f) ImGui::Text("Hải lưu: %.0f%% → hướng %s", m * 100.f, std::fabs(f.x) > std::fabs(f.y) ? (f.x > 0 ? "Đông" : "Tây") : (f.y > 0 ? "Nam" : "Bắc"));
    }
    if (t.ownerCivId) ImGui::Text("Thuộc: %s", s.civName(t.ownerCivId).c_str());
    int bi = s.map.bldAt[s.map.idx(tx, ty)];
    if (bi >= 0 && s.blds[bi].alive) ImGui::Text("%s%s (%.0f/%.0f)", s.cfg.blds[s.blds[bi].type].name.c_str(), s.blds[bi].done ? "" : " [đang xây]", s.blds[bi].hp, s.blds[bi].maxhp);
    ImGui::EndTooltip();
}

}  // namespace wb
