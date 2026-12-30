#pragma once
// Vẽ thế giới: địa hình = 1 texture (1 pixel/ô, chỉ cập nhật ô thay đổi) => chỉ 1 draw call,
// còn cây/tài nguyên/công trình/cư dân được batch vào vài VertexArray, chỉ vẽ phần nhìn thấy.
#include <SFML/Graphics.hpp>
#include <string>

#include "core/CameraCtrl.hpp"
#include "systems/Sim.hpp"

namespace wb {

struct RenderOptions {
    bool territory = true;
    bool agents = true;
    bool resources = true;
    bool buildings = true;
    bool currents = false;      // vẽ mũi tên hải lưu trên mặt biển
    bool settlements = false;   // tên khu định cư và ranh giới nội bộ
};

class RenderSys {
public:
    void loadAssets(const std::string& assetDirectory);
    void init(const Sim& s);
    void flush(const Sim& s);   // cập nhật texture theo các ô thay đổi
    void draw(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const RenderOptions& opt, float animTime);
    void drawBrush(sf::RenderTarget& rt, sf::Vector2f world, float radius, sf::Color color);

    const sf::Texture& terrainTexture() const { return terrainTex_; }
    const sf::Texture& territoryTexture() const { return territoryTex_; }
    bool ready() const { return w_ > 0; }

private:
    int w_ = 0, h_ = 0;
    sf::Image terrainImg_, territoryImg_;
    sf::Texture terrainTex_, territoryTex_;
    sf::Texture environmentTex_, buildingsTex_, humanTex_, miningTex_, animalsTex_, armyTex_, seaTex_;
    bool hasEnvironment_ = false, hasBuildings_ = false, hasHuman_ = false, hasMining_ = false, hasAnimals_ = false;
    bool hasArmy_ = false, hasSea_ = false;
    sf::Texture worldTex_;
    bool hasWorld_ = false;
    sf::VertexArray tri_{sf::Triangles}, add_{sf::Triangles}, lines_{sf::Lines};
    float terrAcc_ = 0;

    sf::Color tileColor(const Sim& s, int x, int y) const;
    void refreshTerritory(const Sim& s);
};

}  // namespace wb
