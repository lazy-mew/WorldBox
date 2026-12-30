#pragma once
// Điều khiển camera: zoom bằng con lăn, kéo chuột để pan, pan cạnh màn hình, WASD/mũi tên.
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>

namespace wb {

class CameraCtrl {
public:
    sf::Vector2f center{128.f, 128.f};
    float tilePx = 4.0f;               // số pixel màn hình trên mỗi ô
    float minPx = 0.8f, maxPx = 64.0f;

    void init(int mapW, int mapH, sf::Vector2u win) {
        mapW_ = mapW; mapH_ = mapH; win_ = win;
        center = {mapW * 0.5f, mapH * 0.5f};
        tilePx = std::clamp(std::min(win.x, win.y) / (float)std::max(mapW, mapH) * 1.05f, minPx, maxPx);
    }
    void setWindow(sf::Vector2u win) { win_ = win; }

    sf::View view() const {
        sf::View v;
        v.setSize(win_.x / tilePx, win_.y / tilePx);
        v.setCenter(center);
        return v;
    }

    // trả về true nếu sự kiện đã được xử lý
    bool handleEvent(const sf::Event& e, bool uiCapturesMouse, bool leftDragPan = false) {
        switch (e.type) {
            case sf::Event::Resized: win_ = {e.size.width, e.size.height}; return false;
            case sf::Event::MouseWheelScrolled:
                if (uiCapturesMouse) return false;
                zoomAt({e.mouseWheelScroll.x, e.mouseWheelScroll.y}, std::pow(1.18f, e.mouseWheelScroll.delta));
                return true;
            case sf::Event::MouseButtonPressed:
                if (uiCapturesMouse) return false;
                if (e.mouseButton.button == sf::Mouse::Right || e.mouseButton.button == sf::Mouse::Middle ||
                    (leftDragPan && e.mouseButton.button == sf::Mouse::Left)) {
                    dragging_ = true; last_ = {e.mouseButton.x, e.mouseButton.y};
                    return true;
                }
                return false;
            case sf::Event::MouseButtonReleased:
                if (e.mouseButton.button == sf::Mouse::Right || e.mouseButton.button == sf::Mouse::Middle ||
                    (leftDragPan && e.mouseButton.button == sf::Mouse::Left)) dragging_ = false;
                return false;
            case sf::Event::MouseMoved:
                if (dragging_) {
                    center.x -= (e.mouseMove.x - last_.x) / tilePx;
                    center.y -= (e.mouseMove.y - last_.y) / tilePx;
                    last_ = {e.mouseMove.x, e.mouseMove.y};
                    clampCenter();
                    return true;
                }
                return false;
            default: return false;
        }
    }

    void update(float dt, bool uiWantsKeyboard) {
        if (!uiWantsKeyboard) {
            float sp = 500.0f / tilePx * dt * (sf::Keyboard::isKeyPressed(sf::Keyboard::LShift) ? 2.5f : 1.0f);
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::W) || sf::Keyboard::isKeyPressed(sf::Keyboard::Up)) center.y -= sp;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::S) || sf::Keyboard::isKeyPressed(sf::Keyboard::Down)) center.y += sp;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::A) || sf::Keyboard::isKeyPressed(sf::Keyboard::Left)) center.x -= sp;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::D) || sf::Keyboard::isKeyPressed(sf::Keyboard::Right)) center.x += sp;
        }
        clampCenter();
    }

    void panAtEdges(float dt, sf::Vector2i mouse, bool uiCapturesMouse) {
        if (uiCapturesMouse || dragging_) return;
        const float edge = 34.0f;
        const float speed = 700.0f / tilePx * dt;
        if (mouse.x <= edge) center.x -= speed;
        if (mouse.x >= (int)win_.x - edge) center.x += speed;
        if (mouse.y <= edge) center.y -= speed;
        if (mouse.y >= (int)win_.y - edge) center.y += speed;
        clampCenter();
    }

    void zoomAt(sf::Vector2i px, float factor) {
        // giữ nguyên điểm thế giới dưới con trỏ
        sf::Vector2f before = pixelToWorld(px);
        tilePx = std::clamp(tilePx * factor, minPx, maxPx);
        sf::Vector2f after = pixelToWorld(px);
        center += before - after;
        clampCenter();
    }
    sf::Vector2f pixelToWorld(sf::Vector2i px) const {
        return {center.x + (px.x - win_.x * 0.5f) / tilePx, center.y + (px.y - win_.y * 0.5f) / tilePx};
    }
    void clampCenter() {
        center.x = std::clamp(center.x, 0.0f, (float)mapW_);
        center.y = std::clamp(center.y, 0.0f, (float)mapH_);
    }
    // Vùng ô đang nhìn thấy (đã nới 1 ô)
    void visibleRect(int& x0, int& y0, int& x1, int& y1) const {
        float hw = win_.x * 0.5f / tilePx, hh = win_.y * 0.5f / tilePx;
        x0 = std::max(0, (int)std::floor(center.x - hw) - 1); y0 = std::max(0, (int)std::floor(center.y - hh) - 1);
        x1 = std::min(mapW_ - 1, (int)std::ceil(center.x + hw) + 1); y1 = std::min(mapH_ - 1, (int)std::ceil(center.y + hh) + 1);
    }
    sf::Vector2u window() const { return win_; }

private:
    int mapW_ = 256, mapH_ = 256;
    sf::Vector2u win_{1280, 720};
    bool dragging_ = false;
    sf::Vector2i last_{0, 0};
};

}  // namespace wb
