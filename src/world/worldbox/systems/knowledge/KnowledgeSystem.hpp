#pragma once
// Hệ kiến thức của các vương quốc.
//  - Mỗi vương quốc có bậc + kinh nghiệm ở 8 lĩnh vực (Gỗ, Đá, Luyện kim, Nông nghiệp, Hàng hải, Quân sự, Thương mại, Học thuật).
//  - Kinh nghiệm tăng nhờ "học bằng làm" (đo từ trạng thái thế giới mỗi giây) và nhờ viện nghiên cứu / trí thông minh / tộc.
//  - Trần bậc chung do trường học / viện nghiên cứu / viện hàn lâm quyết định; trần theo lĩnh vực cần công trình thực hành.
//  - Bậc cao hơn trần sẽ bị quên dần; dân số sụt mạnh cũng làm quên.
//  - Mục mở khoá (công trình / khả năng / trang bị) là DẪN XUẤT từ bậc hiện tại: đạt đủ yêu cầu thì mở, tụt bậc thì mất.
// Hệ tri thức đọc trạng thái Sim và được Sim cập nhật mỗi tick.
#include <array>
#include <deque>
#include <iosfwd>
#include <string>
#include <vector>

#include "core/Types.hpp"
#include "systems/knowledge/KnowledgeConfig.hpp"

namespace wb {
struct Civ;
struct Sim;

namespace knowledge {

class KnowledgeSystem {
public:
    explicit KnowledgeSystem(KnowledgeConfig cfg = KnowledgeConfig::defaults());

    const KnowledgeConfig& config() const { return cfg_; }
    void setConfig(KnowledgeConfig cfg);       // đổi cấu hình (giữ nguyên bậc đã có)
    void reset();                              // thế giới mới
    void resetCiv(int civ, int race);           // khởi tạo lại khi một ID vương quốc được tái sử dụng

    // Gọi mỗi tick; phần nặng chạy 1 lần / giây. Tự reset nếu thế giới bị thay (thời gian lùi).
    void update(const Sim& s, float dt);
    void rebuildDerivedState(const Sim& s);  // khôi phục giới hạn/mở khóa sau khi nạp thế giới, không cộng XP

    // ---- truy vấn
    int level(int civ, Domain d) const;
    float xp(int civ, Domain d) const;
    float xpNeeded(int civ, Domain d) const;           // kinh nghiệm cần cho bậc kế (0 nếu đã tối đa)
    float progress01(int civ, Domain d) const;
    int cap(int civ, Domain d) const;                  // trần bậc hiện tại của lĩnh vực này
    int globalCap(int civ) const { return civ > 0 && civ < (int)civs_.size() ? civs_[civ].globalCap : cfg_.capBase; }
    bool knows(int civ, Domain d, int lvl) const { return level(civ, d) >= lvl; }
    float averageLevel(int civ) const;

    bool unlocked(int civ, const std::string& unlockId) const;
    bool unlockedAt(int civ, int unlockIndex) const;
    // Công trình / khả năng không được định nghĩa trong cấu hình => luôn được phép (an toàn cho code cũ).
    bool allowsBuilding(int civ, const std::string& buildingKey) const { return allows(civ, UnlockKind::Building, buildingKey); }
    bool allowsAbility(int civ, const std::string& abilityKey) const { return allows(civ, UnlockKind::Ability, abilityKey); }
    bool allowsEquipment(int civ, const std::string& key) const { return allows(civ, UnlockKind::Equipment, key); }
    float modifier(int civ, const std::string& key) const;     // tổng hiệu ứng số học của các mục đã mở
    // Còn thiếu gì để mở mục này (rỗng nếu đã mở được)
    std::vector<Missing> missing(int civ, const std::string& unlockId) const;
    // 0 = khoá, 1 = sắp mở (chỉ thiếu 1 bậc / 1 mục phụ thuộc), 2 = đã mở
    int state(int civ, int unlockIndex) const;
    int unlockedCount(int civ) const;

    // ---- nguồn học trực tiếp (gọi từ các hệ thống khác khi tích hợp)
    void learn(int civ, Domain d, float amount, const std::string& why = {});
    void inherit(int child, int parent, float fraction);   // ly khai: con thừa hưởng kiến thức của nước mẹ
    void transfer(int from, int to, float fraction);       // chinh phục / sáp nhập: học một phần từ nước bị chiếm

    // ---- nhật ký
    const std::deque<KnowledgeEvent>& events() const { return events_; }
    std::vector<KnowledgeEvent> drainEvents();             // lấy các sự kiện chưa đọc (để ghi vào Sim::log)

    // ---- lưu / tải (chỉ trạng thái, cấu hình do file JSON/mặc định cung cấp)
    bool write(std::ostream& out) const;
    bool read(std::istream& in);

private:
    struct CivState {
        bool init = false;
        bool synced = false;                     // đã chụp mốc tồn kho đầu tiên (tránh đột biến sau khi tải)
        std::array<int, kDomains> level{};
        std::array<float, kDomains> xp{};
        std::array<int, kDomains> cap{};
        int globalCap = 2;
        std::vector<uint8_t> unlocked;           // theo chỉ số cfg_.unlocks
        std::vector<uint8_t> stateCache;         // 0/1/2
        float lastStock[R_COUNT] = {0};
        int lastCasualties = 0;
        int race = 0, pop = 0, peakPop = 0;
        float intel = 0.5f;
    };
    CivState* st(int civ) { return civ > 0 && civ < (int)civs_.size() ? &civs_[civ] : nullptr; }
    const CivState* st(int civ) const { return civ > 0 && civ < (int)civs_.size() ? &civs_[civ] : nullptr; }
    bool allows(int civ, UnlockKind kind, const std::string& key) const;
    void initializeCiv(CivState& state, int race);
    float rate(const char* key) const;
    void step(const Sim& s, float dt);
    void gather(const Sim& s, const Civ& c, CivState& cs, float dt, std::array<float, kDomains>& gain);
    void addXp(int civ, CivState& cs, int d, float amount, int year, const std::string& why = {});
    void applyDecay(CivState& cs, int civ, float dt, int year);
    void computeCaps(const Sim& s, const Civ& c, CivState& cs);
    void evalUnlocks(CivState& cs, int civ, int year, bool announce);
    void share(const Sim& s, float dt);
    void push(KnowledgeEvent e);

    KnowledgeConfig cfg_;
    std::vector<CivState> civs_;          // chỉ số = id vương quốc (id 1..N)
    std::deque<KnowledgeEvent> events_;
    size_t drained_ = 0;                  // số sự kiện đã drain (tính theo tổng đã sinh)
    size_t produced_ = 0;
    float acc_ = 0, shareAcc_ = 0;
    double lastTime_ = 0;
};

}  // namespace knowledge
}  // namespace wb
