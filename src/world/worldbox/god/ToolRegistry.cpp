#include "god/GodTool.hpp"

#include <algorithm>

namespace wb {

ToolRegistry& ToolRegistry::instance() {
    static ToolRegistry r;   // dựng khi dùng lần đầu: tránh lỗi thứ tự khởi tạo của các biến static đăng ký
    return r;
}

void ToolRegistry::add(std::unique_ptr<IGodTool> tool) { tools_.push_back(std::move(tool)); }

IGodTool* ToolRegistry::find(const std::string& id) const {
    for (const auto& t : tools_) if (t->info().id == id) return t.get();
    return nullptr;
}

std::vector<IGodTool*> ToolRegistry::group(ToolGroup g) const {
    std::vector<IGodTool*> out;
    for (const auto& t : tools_) if (t->info().group == g) out.push_back(t.get());
    std::stable_sort(out.begin(), out.end(), [](IGodTool* a, IGodTool* b) { return a->info().order < b->info().order; });
    return out;
}

const char* ToolRegistry::groupName(ToolGroup g) {
    switch (g) {
        case ToolGroup::Power: return "Quyền năng";
        case ToolGroup::Terrain: return "Địa hình";
        case ToolGroup::Event: return "Biến cố";
        case ToolGroup::Creature: return "Sinh vật";
        case ToolGroup::Animal: return "Động vật";
        case ToolGroup::Construction: return "Xây dựng";
        case ToolGroup::AdvancedConstruction: return "Công trình chuyên dụng";
        default: return "";
    }
}

}  // namespace wb
