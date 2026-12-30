#pragma once
// Dữ liệu cấu hình hệ kiến thức: lĩnh vực, đường cong kinh nghiệm, danh sách mục mở khoá, tốc độ học.
// Có bản mặc định trong code (defaults()) và có thể ghi đè hoàn toàn bằng assets/knowledge.json (loadFile).
#include <map>
#include <string>
#include <vector>

#include "systems/knowledge/KnowledgeTypes.hpp"

namespace wb {
namespace knowledge {

struct KnowledgeConfig {
    std::vector<DomainDef> domains;            // đúng kDomains phần tử, theo thứ tự enum Domain
    std::vector<UnlockDef> unlocks;
    std::map<std::string, float> rates;        // hệ số "học bằng làm", xem KnowledgeSystem.cpp
    // Trần bậc chung: capBase + (có trường học) + (có viện nghiên cứu) + (có viện hàn lâm)
    int capBase = 2;
    std::string capBuildings[3] = {"school", "research", "academy"};
    int practiceFreeLevel = 2;                 // không có công trình thực hành thì kẹt ở bậc này
    float decayRate = 0.04f;                   // tốc độ quên khi vượt trần (phần của ngưỡng bậc / giây)
    float crashDecay = 0.002f;                 // quên khi dân số sụt mạnh
    float shareInterval = 10.f;                // giây giữa các lần lan truyền kiến thức
    float shareStrength = 0.25f;               // tỉ lệ chênh lệch kiến thức được học qua giao lưu
    int maxEvents = 400;

    static KnowledgeConfig defaults();
    // Trả về danh sách lỗi (rỗng = hợp lệ): id trùng, id lạ, chu trình phụ thuộc, bậc ngoài 0..5...
    std::vector<std::string> validate() const;
    const UnlockDef* findUnlock(const std::string& id) const;
    int unlockIndex(const std::string& id) const;

    bool saveFile(const std::string& path) const;
    // Đọc JSON; trả về false (và không đổi *this) nếu file lỗi hoặc không hợp lệ. `error` nhận lý do.
    bool loadFile(const std::string& path, std::string* error = nullptr);
    std::string toJson() const;
    bool fromJson(const std::string& text, std::string* error = nullptr);
};

const char* kindName(UnlockKind k);

}  // namespace knowledge
}  // namespace wb
