#pragma once
#include <SFML/Graphics.hpp>

namespace wb {
struct Sim;
class CameraCtrl;
namespace frontier_draw {
void ground(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const sf::Texture& world, float anim);
void actors(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const sf::Texture& world, float anim);
sf::Vector2f shake(const Sim& s, float anim);
}  // namespace frontier_draw
}  // namespace wb
