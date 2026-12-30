#pragma once
// Tài nguyên giao diện: khung gỗ bar.png, icon cắt từ tools.png / animals.png / human.png, font.
#include <SFML/Graphics.hpp>
#include <array>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

#include "imgui.h"
#include "god/GodTool.hpp"

namespace wb {

struct IconImage {
    ImTextureID tex = nullptr;
    ImVec2 uv0{0, 0}, uv1{1, 1};
    float aspect = 1.f;     // rộng / cao của vùng cắt
    bool valid() const { return tex != nullptr; }
};

class HudAssets {
public:
    bool load(const std::filesystem::path& sourcesDir);
    IconImage icon(const IconRef& ref) const;     // icon không hợp lệ -> hiện chữ trắng
    IconImage bar() const;                        // toàn bộ khung bar.png
    bool hasBar() const { return hasBar_; }
    sf::Vector2f barSize() const { return {(float)barTex_.getSize().x, (float)barTex_.getSize().y}; }

    // Ảnh UI do tools/make_ui_assets.py sinh ra (nút gỗ, thanh trên, khung cửa sổ, bảng tên, icon, dấu agent).
    struct UiImage { ImTextureID tex = nullptr; int w = 0, h = 0; bool valid() const { return tex != nullptr; } };
    enum UiIcon { IconTools = 0, IconStats, IconRaces, IconAgent, IconSave, IconHistory, IconMap, IconCurrents, IconCount };
    const UiImage& uiButton() const { return uiButton_; }       // 3 trạng thái ghép ngang: thường | rê chuột | nhấn
    const UiImage& uiTopbar() const { return uiTopbar_; }
    const UiImage& uiWindow() const { return uiWindow_; }
    const UiImage& uiNameplate() const { return uiNameplate_; }
    const UiImage& agentMarker() const { return agentMarker_; }
    const UiImage& uiNode() const { return uiNode_; }
    const UiImage& uiDomains() const { return uiDomains_; }
    const UiImage& uiPips() const { return uiPips_; }
    IconImage fileIcon(const std::string& name) const;         // sources/icons/<name>.png (nạp khi cần)
    IconImage uiIcon(int index) const;                         // index: UiIcon

    ImFont* fontSmall = nullptr;                  // do HudManager gán sau khi nạp font

private:
    struct Sheet { sf::Texture tex; std::vector<sf::IntRect> rects; int cols = 1; bool ok = false; };
    bool loadSheet(const std::filesystem::path& file, int cols, int rows, bool detectBands, Sheet& out);
    static ImTextureID handle(const sf::Texture& t);
    sf::Texture barTex_, buttonTex_, topbarTex_, windowTex_, nameplateTex_, iconsTex_, markerTex_;
    sf::Texture nodeTex_, domainsTex_, pipsTex_;
    UiImage uiButton_, uiTopbar_, uiWindow_, uiNameplate_, agentMarker_, uiIcons_;
    UiImage uiNode_, uiDomains_, uiPips_;
    bool loadUi(const std::filesystem::path& file, sf::Texture& tex, UiImage& out);
    bool hasBar_ = false;
    std::filesystem::path dir_;
    mutable std::map<std::string, sf::Texture> fileIcons_;
    std::map<std::string, Sheet> sheets_;
};

}  // namespace wb
