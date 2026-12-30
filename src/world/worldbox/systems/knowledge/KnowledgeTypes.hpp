#pragma once
// Hệ KIẾN THỨC của vương quốc: 8 lĩnh vực, mỗi lĩnh vực có bậc 0..5.
// Công trình / khả năng / trang bị chỉ mở khoá khi vương quốc đạt đủ các bậc yêu cầu
// (ví dụ "Đóng thuyền buôn" = Hàng hải >= 3 + Gỗ >= 4 + đã mở Bến cảng).
// File này chỉ chứa kiểu dữ liệu thuần, không phụ thuộc Sim / đồ hoạ.
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace wb {
namespace knowledge {

enum class Domain : uint8_t { Wood = 0, Stone, Metal, Farming, Maritime, Military, Trade, Scholar, Count };
constexpr int kDomains = (int)Domain::Count;
constexpr int kMaxLevel = 5;
constexpr int kRaces = 4;

inline int idx(Domain d) { return (int)d; }

struct DomainDef {
    std::string key;                       // "wood", "maritime"...
    std::string name;                      // tên hiển thị
    uint8_t r = 200, g = 200, b = 200;     // màu thanh tiến độ
    std::array<float, kMaxLevel> xpToNext{};   // kinh nghiệm cần để lên bậc 1..5
    std::array<float, kRaces> raceAffinity{};  // hệ số học theo tộc (Người, Yêu tinh, Orc, Người lùn)
    std::vector<std::string> practiceBuildings; // cần ÍT NHẤT một công trình này mới vượt được bậc `practiceFreeLevel`
};

struct Requirement {
    Domain domain = Domain::Wood;
    int level = 0;
};

enum class UnlockKind : uint8_t { Ability = 0, Building, Equipment, Milestone };

struct UnlockDef {
    std::string id;                        // duy nhất, ví dụ "ship_trade"
    std::string name, desc;
    UnlockKind kind = UnlockKind::Ability;
    std::string target;                    // khoá công trình ("harbor") hoặc khả năng ("ship_trade") mà nó mở
    std::vector<Requirement> requires;     // phần tử đầu tiên quyết định ô trên sơ đồ (làn + cột)
    std::vector<std::string> requiresUnlocks;  // phải mở các mục này trước (mũi tên trên sơ đồ)
    int minPop = 0;
    float minIntel = 0.f;
    std::map<std::string, float> modifiers;    // hiệu ứng số học khi mở, ví dụ {"ship_speed", 0.25}

    Domain lane() const { return requires.empty() ? Domain::Scholar : requires.front().domain; }
    int column() const { return requires.empty() ? 0 : requires.front().level; }
};

struct Missing {
    std::string what;                      // "Hàng hải", "Bến cảng", "Dân"...
    int have = 0, need = 0;
    std::string text() const { return what + " " + std::to_string(have) + "/" + std::to_string(need); }
};

struct KnowledgeEvent {
    enum Type : uint8_t { LevelUp, LevelDown, Unlocked, Lost, Learned, Shared, Inherited } type = LevelUp;
    int year = 0;
    int civ = 0;
    Domain domain = Domain::Wood;
    int level = 0;
    std::string text;
};

}  // namespace knowledge
}  // namespace wb
