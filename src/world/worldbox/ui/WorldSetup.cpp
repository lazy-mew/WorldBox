#include "ui/WorldSetup.hpp"

#include <algorithm>

#include "imgui.h"

namespace wb {

void drawWorldSetupOptions(HudState& state, const Config& config) {
    ImGui::InputInt("Seed", &state.seedInput);

    static const char* sizes[] = {"128", "256", "384", "512"};
    int sizeIndex = state.newSize <= 128 ? 0 : state.newSize <= 256 ? 1 : state.newSize <= 384 ? 2 : 3;
    if (ImGui::Combo("Kích thước", &sizeIndex, sizes, 4))
        state.newSize = 128 * (sizeIndex + 1);

    static const char* layouts[] = {
        "Đại địa (cơ bản)", "Đảo tròn", "Tứ cực (4 lục địa)",
        "Quần đảo", "Vành khuyên", "Song lục địa"
    };
    static const char* descriptions[] = {
        "Một lục địa lớn ở giữa, biển bao quanh rìa bản đồ.",
        "Đảo lớn hình tròn giữa đại dương.",
        "Bốn khối đất ở Bắc, Đông, Nam và Tây.",
        "Nhiều đảo rải rác, có các eo biển ngăn cách.",
        "Lục địa hình vành đai bao quanh biển giữa.",
        "Hai lục địa lớn ngăn cách bởi một dải biển."
    };
    int layout = std::clamp(static_cast<int>(state.worldLayout), 0,
                            static_cast<int>(WorldLayout::Count) - 1);
    if (ImGui::Combo("Kiểu thế giới", &layout, layouts, static_cast<int>(WorldLayout::Count)))
        state.worldLayout = static_cast<WorldLayout>(layout);
    ImGui::TextWrapped("%s", descriptions[layout]);

    ImGui::Checkbox("Rải dân lúc bắt đầu", &state.autoSpawnNew);
    ImGui::TextUnformatted("Số cư dân khởi đầu theo từng tộc");
    for (int race = 0; race < RACE_COUNT; race++) {
        ImGui::PushID(race);
        ImGui::Text("%s", config.races[race].name.c_str());
        ImGui::SameLine();
        ImGui::SetNextItemWidth(110.f);
        ImGui::InputInt("##population", &state.startingPopulation[race], 1, 5);
        state.startingPopulation[race] = std::clamp(state.startingPopulation[race], 0, 500);
        ImGui::PopID();
    }
}

}  // namespace wb
