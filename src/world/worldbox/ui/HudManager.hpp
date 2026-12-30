#pragma once
// Điều phối giao diện Dear ImGui: thanh trên cùng (khung gỗ), toast, tooltip, nhãn agent trên bản đồ.
// Các bảng cụ thể nằm trong ui/panels/*.cpp và tự đăng ký (xem ui/Panel.hpp).
#include <SFML/Graphics.hpp>
#include <string>

#include "ui/HudAssets.hpp"
#include "ui/Panel.hpp"

namespace wb {

class HudManager {
public:
    bool init(sf::RenderWindow& w, const std::string& fontPath, const std::string& sourcesDir);
    void processEvent(sf::RenderWindow& w, const sf::Event& e);
    void beginFrame(sf::RenderWindow& w, sf::Time dt);
    void draw(HudContext& ctx);
    void tileTooltip(const Sim& s, int tx, int ty);   // gọi khi chuột đang ở trên thế giới
    void render(sf::RenderWindow& w);
    void shutdown(sf::RenderWindow& w);
    bool wantMouse() const;
    bool wantKeyboard() const;
    const HudAssets& assets() const { return assets_; }

private:
    void startScreen(HudContext& c);
    void topBar(HudContext& c);
    void agentLabels(HudContext& c);
    void settlementOverlay(HudContext& c);
    HudAssets assets_;
};

}  // namespace wb
