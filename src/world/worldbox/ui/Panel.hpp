#pragma once
// Khung bảng giao diện: mỗi bảng (công cụ, thống kê, chỉ số tộc, agent, lịch sử...) là một lớp IPanel
// nằm trong một file riêng và tự đăng ký bằng WB_REGISTER_PANEL — thêm bảng mới không cần sửa HudManager.
#include <array>
#include <memory>
#include <string>
#include <vector>

#include "core/CameraCtrl.hpp"
#include "god/GodTool.hpp"
#include "systems/AgentIntegration.hpp"
#include "systems/RenderSys.hpp"
#include "systems/Sim.hpp"
#include "systems/WorldSnapshots.hpp"
#include "ui/HudAssets.hpp"

namespace wb {

struct HudState {
    bool paused = false;
    float speed = 1.0f;
    RenderOptions opt;
    int selectedCiv = 0;
    int newSize = 256;
    int seedInput = 1;
    WorldLayout worldLayout = WorldLayout::Greatland;
    std::array<int, RACE_COUNT> startingPopulation{{12, 12, 12, 12}};
    bool autoSpawnNew = true;
    bool showStartScreen = true;
    int selectedBuilding = -1;
    uint32_t followAgent = 0;             // ID controller của agent-RL đang được camera bám theo (0: không)
    // yêu cầu gửi cho main
    bool reqNewWorld = false, reqSave = false, reqLoad = false, reqSpawn = false, reqUndo = false;
    int reqSnapSave = 0, reqSnapLoad = 0;     // ô nhớ 1..3
    std::string reqInstantTool;               // công cụ instant vừa được bấm ô (main sẽ chạy)
    std::string toast;
    float toastT = 0;
    float fps = 0;
    void say(const std::string& t) { toast = t; toastT = 2.5f; }
};

struct HudContext {
    Sim& sim;
    ToolState& tool;
    HudState& st;
    RenderSys& rs;
    CameraCtrl& cam;
    AgentIntegration& agents;
    WorldSnapshots& snaps;
    const HudAssets& assets;
};

class IPanel {
public:
    virtual ~IPanel() = default;
    virtual const char* key() const = 0;        // khoá duy nhất
    virtual const char* label() const = 0;      // chữ trên nút ở thanh trên
    virtual int order() const { return 100; }   // thứ tự nút trên thanh trên
    virtual bool showInTopBar() const { return true; }
    virtual int iconIndex() const { return -1; }   // icon trên nút (HudAssets::UiIcon), -1: chỉ chữ
    virtual void draw(HudContext& ctx) = 0;     // chỉ được gọi khi visible == true
    bool visible = false;
};

class PanelRegistry {
public:
    static PanelRegistry& instance() { static PanelRegistry r; return r; }
    void add(std::unique_ptr<IPanel> p) { panels_.push_back(std::move(p)); }
    const std::vector<std::unique_ptr<IPanel>>& all() const { return panels_; }
    IPanel* find(const std::string& key) const {
        for (const auto& p : panels_) if (key == p->key()) return p.get();
        return nullptr;
    }
private:
    std::vector<std::unique_ptr<IPanel>> panels_;
};

template <class T> struct PanelRegistrar {
    PanelRegistrar(bool startVisible = false) {
        auto p = std::make_unique<T>();
        p->visible = startVisible;
        PanelRegistry::instance().add(std::move(p));
    }
};
#define WB_REGISTER_PANEL(T, startVisible) static ::wb::PanelRegistrar<T> wbPanelRegistrar_##T(startVisible);

}  // namespace wb
