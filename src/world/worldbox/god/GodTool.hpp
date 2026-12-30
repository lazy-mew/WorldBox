#pragma once
// Khung "Quyền năng của Chúa". Mỗi quyền năng là một lớp kế thừa IGodTool, nằm trong một file riêng
// và tự đăng ký bằng macro WB_REGISTER_TOOL. Thêm quyền năng mới = thêm 1 file (xem god/tools/_ToolTemplate.cpp.sample),
// không phải sửa main.cpp, HUD hay bất kỳ file nào khác.
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "systems/Sim.hpp"

namespace wb {

// Mỗi nhóm = một trang trên bảng công cụ (bar.png có 24 ô mỗi trang).
enum class ToolGroup : uint8_t { Power = 0, Terrain, Event, Creature, Animal, Construction, AdvancedConstruction, Count };

// Icon lấy từ một sprite sheet trong assets/sources (tools / animals / human). sheet == nullptr: không có ảnh -> hiện chữ trắng.
struct IconRef {
    const char* sheet = nullptr;
    int col = 0, row = 0;
};

struct ToolVariant {
    std::string label;
    IconRef icon;
};

struct ToolInfo {
    std::string id;                 // khoá duy nhất, ví dụ "lightning"
    std::string label;              // tên hiển thị (tiếng Việt)
    std::string hint;               // mô tả ngắn khi rê chuột
    ToolGroup group = ToolGroup::Power;
    int order = 0;                  // thứ tự trong trang
    IconRef icon;
    std::vector<ToolVariant> variants;   // nếu có: mỗi biến thể chiếm một ô (vd. 24 loài động vật)
    bool usesBrush = false;         // hiện vòng tròn cọ và thanh chỉnh cỡ cọ
    bool continuous = false;        // giữ chuột để vẽ liên tục (cọ)
    bool instant = false;           // bấm ô là chạy luôn (không cần chọn rồi bấm lên bản đồ)
    bool panWithLeftDrag = false;   // chuột trái kéo bản đồ (công cụ quan sát)
    bool showPreview = true;        // vẽ vòng cọ xem trước
};

struct ToolState {
    std::string tool = "inspect";
    int variant = 0;                // biến thể đang chọn (loài, tộc, địa hình...)
    int race = 0;                   // tộc đang chọn ở trang "Sinh vật" (dùng cho Agent ngẫu nhiên)
    int brush = 3;                  // bán kính cọ
    char agentName[64] = "Agent";   // tên đặt cho agent
    int mission = 0;                // MissionType; -1 = để AI tự học (RL)
    int missionCiv = 0;             // vương quốc mục tiêu (nếu nhiệm vụ cần)
    int missionTarget = -1;         // ô đích đã chọn trên bản đồ (-1 = tự chọn)
};

// Dịch vụ do chương trình chính cung cấp cho công cụ (để công cụ không phụ thuộc UI / agent).
struct GodServices {
    enum class Overlay : uint8_t { KingdomTerritory, SettlementTerritories };
    std::function<bool(int race, float x, float y, const std::string& name, std::string& error)> spawnAgent;
    std::function<bool(int race, std::string& error)> spawnRandomAgent;
    std::function<void(const std::string&)> toast;
    std::function<void(int tile)> setMissionTarget;
    std::function<void(Overlay)> toggleOverlay;
    void say(const std::string& t) const { if (toast) toast(t); }
};

struct ToolContext {
    Sim& sim;
    const ToolState& state;
    GodServices& services;
    float wx = 0, wy = 0;           // vị trí con trỏ trong thế giới
    bool click = false;             // true ở frame vừa bấm chuột
    float dt = 0;
    int variant() const { return state.variant; }
    int brush() const { return state.brush; }
};

class IGodTool {
public:
    virtual ~IGodTool() = default;
    virtual const ToolInfo& info() const = 0;
    // Gọi khi chuột đang bấm trên thế giới (click = true ở lần bấm đầu); với công cụ instant gọi ngay khi bấm ô.
    virtual void use(ToolContext& ctx) = 0;
    virtual void onSelected(Sim&) {}
    virtual void onDeselected(Sim&) {}
    // Dòng trạng thái hiện dưới bảng công cụ (vd. "Đã chọn nước A, hãy chọn nước B").
    virtual std::string status() const { return {}; }
};

class ToolRegistry {
public:
    static ToolRegistry& instance();
    void add(std::unique_ptr<IGodTool> tool);
    IGodTool* find(const std::string& id) const;
    // Danh sách công cụ của một nhóm, đã sắp theo `order`.
    std::vector<IGodTool*> group(ToolGroup g) const;
    const std::vector<std::unique_ptr<IGodTool>>& all() const { return tools_; }
    static const char* groupName(ToolGroup g);

private:
    std::vector<std::unique_ptr<IGodTool>> tools_;
};

template <class T> struct ToolRegistrar {
    ToolRegistrar() { ToolRegistry::instance().add(std::make_unique<T>()); }
};
#define WB_REGISTER_TOOL(T) static ::wb::ToolRegistrar<T> wbToolRegistrar_##T;

}  // namespace wb
