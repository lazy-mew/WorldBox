// Vẽ địa hình mở rộng, đường buôn, cướp/phù thủy, đạn, thiên tai và mùa.
#include "systems/RenderFrontier.hpp"

#include <algorithm>
#include <cmath>

#include "core/CameraCtrl.hpp"
#include "systems/FrontierSystem.hpp"
#include "systems/Sim.hpp"

namespace wb {
namespace frontier_draw {
namespace {

void sprite(sf::VertexArray& va, int cell, float x, float y, float w, float h, sf::Color c = sf::Color::White) {
    const float u = (cell % 8) * 64.f, v = (cell / 8) * 64.f;
    va.append({{x, y}, c, {u, v}});
    va.append({{x + w, y}, c, {u + 64, v}});
    va.append({{x + w, y + h}, c, {u + 64, v + 64}});
    va.append({{x, y + h}, c, {u, v + 64}});
}
void centered(sf::VertexArray& va, int cell, float x, float y, float size) { sprite(va, cell, x - size * 0.5f, y - size * 0.75f, size, size); }
void disc(sf::RenderTarget& rt, float x, float y, float r, sf::Color fill, sf::Color edge = sf::Color::Transparent, float thick = 0.f) {
    sf::CircleShape c(r, 36);
    c.setOrigin(r, r); c.setPosition(x, y); c.setFillColor(fill); c.setOutlineColor(edge); c.setOutlineThickness(thick);
    rt.draw(c);
}
float noise(int a, int b) { return std::fmod(std::fabs(std::sin(a * 12.9898f + b * 78.233f) * 43758.547f), 1.f); }

}  // namespace

void ground(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const sf::Texture& tex, float anim) {
    if ((int)s.feat.size() != s.map.count() || cam.tilePx < 5.f) return;
    int x0, y0, x1, y1;
    cam.visibleRect(x0, y0, x1, y1);
    sf::VertexArray art(sf::Quads), ripples(sf::Lines), water(sf::Quads);
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            const int t = s.map.idx(x, y);
            const int f = s.feat[t];
            if (!f) continue;
            sf::Color wash = sf::Color::Transparent;   // phủ màu lên trên ô đất để địa hình nổi rõ
            if (f == FEAT_RIVER || f == FEAT_BRIDGE) wash = frontier::season(s) == 3 ? sf::Color(200, 230, 245) : sf::Color(62, 140, 214);
            else if (f == FEAT_SWAMP) wash = sf::Color(50, 80, 62, 150);
            else if (f == FEAT_SACRED) wash = sf::Color(60, 220, 190, 70);
            else if (f == FEAT_CORRUPT) wash = sf::Color(120, 50, 150, 120);
            else if (f == FEAT_HILL) wash = sf::Color(150, 130, 60, 60);
            if (wash.a) for (const sf::Vector2f p : {sf::Vector2f(x, y), sf::Vector2f(x + 1, y), sf::Vector2f(x + 1, y + 1), sf::Vector2f(x, y + 1)}) water.append({p, wash});
            if (s.map.bldAt[t] >= 0) continue;
            const float n = noise(x, y);
            if (f == FEAT_RIVER) {
                const float p = std::fmod(anim * 0.6f + n, 1.f);
                ripples.append({{x + 0.2f, y + p}, sf::Color(220, 245, 255, 150)});
                ripples.append({{x + 0.6f, y + p}, sf::Color(220, 245, 255, 0)});
            } else if (f == FEAT_BRIDGE) sprite(art, 24, x - 0.1f, y - 0.1f, 1.2f, 1.2f);
            else if (f == FEAT_SWAMP && n < 0.45f) sprite(art, n < 0.2f ? 12 : 11, x - 0.2f, y - 0.3f, 1.4f, 1.4f);
            else if (f == FEAT_HILL && n < 0.4f) sprite(art, 13, x - 0.4f, y - 0.6f, 1.8f, 1.8f);
            else if (f == FEAT_CORRUPT && n < 0.12f) sprite(art, 7, x - 0.3f, y - 0.9f, 1.6f, 1.8f, sf::Color(220, 170, 255));
            else if (f == FEAT_RUIN || f == FEAT_RUIN_USED) centered(art, 15, x + 0.5f, y + 0.5f, 2.6f);
            else if (f == FEAT_CAVE) centered(art, 14, x + 0.5f, y + 0.5f, 2.6f);
        }
    rt.draw(water);
    rt.draw(ripples);
    rt.draw(art, sf::RenderStates(&tex));
}

void actors(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const sf::Texture& tex, float anim) {
    const float px = cam.tilePx;
    const float big = std::max(2.0f, 18.f / px);   // luôn đủ lớn để nhận ra khi thu nhỏ
    sf::VertexArray art(sf::Quads), lines(sf::Lines);

    if (s.showRoutes)
        for (const Caravan& c : s.caravans) {      // đường buôn: nét đứt chạy theo hướng chở hàng
            const sf::Color col = c.sea ? sf::Color(150, 220, 255, 220) : sf::Color(255, 214, 90, 220);
            for (size_t k = 0; k + 1 < c.route.size(); k++) {
                if ((k + (size_t)(anim * 3)) % 3 == 0) continue;
                const int a = c.route[k], b = c.route[k + 1];
                lines.append({{a % s.map.w + 0.5f, a / s.map.w + 0.5f}, col});
                lines.append({{b % s.map.w + 0.5f, b / s.map.w + 0.5f}, col});
            }
        }
    for (const Caravan& c : s.caravans) centered(art, c.sea ? 23 : 22, c.x, c.y, big);

    // ---- Đường hành quân: mũi tên + cờ hiệu ----
if (s.showMarchRoutes) {
    for (const MarchRoute& mr : s.marchRoutes) {
        if (mr.path.size() < 2) continue;
        const Civ* A = s.civ(mr.fromCiv);
        if (!A) continue;
        const sf::Color col(A->color.r, A->color.g, A->color.b, 230);
        const sf::Color colDim(A->color.r, A->color.g, A->color.b, 90);

        // 1) Đường mũi tên (nét đứt chạy theo hướng A -> B)
        const size_t n = mr.path.size();
        for (size_t k = 0; k + 1 < n; k++) {
            if (((k + (size_t)(mr.progress * n * 3)) % 3) == 0) continue;
            const int a = mr.path[k], b = mr.path[k + 1];
            lines.append({{a % s.map.w + 0.5f, a / s.map.w + 0.5f}, col});
            lines.append({{b % s.map.w + 0.5f, b / s.map.w + 0.5f}, col});
        }

        // 2) Đầu mũi tên tại đích (toTile)
        {
            const int last = mr.path.back();
            const int prev = mr.path[n - 2];
            sf::Vector2f tip(last % s.map.w + 0.5f, last / s.map.w + 0.5f);
            sf::Vector2f dir = tip - sf::Vector2f(prev % s.map.w + 0.5f, prev / s.map.w + 0.5f);
            const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
            if (len > 1e-4f) {
                dir /= len;
                const sf::Vector2f side(-dir.y, dir.x);
                const float head = 1.2f;
                lines.append({tip, col}); lines.append({tip - dir * head + side * head * 0.6f, col});
                lines.append({tip, col}); lines.append({tip - dir * head - side * head * 0.6f, col});
            }
        }

        // 3) Cờ hiệu phe tấn công tại điểm xuất phát (fromTile)
        {
            const int start = mr.path.front();
            const float fx = start % s.map.w + 0.5f;
            const float fy = start / s.map.w + 0.5f;
            const float poleH = 2.2f;
            lines.append({{fx, fy}, sf::Color(120, 90, 60)});
            lines.append({{fx, fy - poleH}, sf::Color(120, 90, 60)});
            const float fw = 1.0f, fh = 0.65f;
            art.append({{fx, fy - poleH}, col});
            art.append({{fx + fw, fy - poleH}, col});
            art.append({{fx + fw, fy - poleH + fh}, col});
            art.append({{fx, fy - poleH + fh}, col});
            disc(rt, fx + fw * 0.5f, fy - poleH + fh * 0.5f, 0.9f, sf::Color::Transparent, colDim, 0.12f);
        }
    }
}

    for (const Rogue& g : s.rogues) {
        const float bob = std::fabs(std::sin(anim * 6 + g.homeX)) * 0.15f;
        for (const float home : {0.f}) { (void)home; centered(art, g.type == ROGUE_BANDIT ? 21 : 20, g.homeX, g.homeY, big * 1.1f); }
        centered(art, 16 + g.type, g.x, g.y - bob, big);
        if (g.hiredFor > 0) { const Civ* c = s.civ(g.hiredBy); if (c) disc(rt, g.x, g.y, big * 0.4f, sf::Color::Transparent, sf::Color(c->color.r, c->color.g, c->color.b), big * 0.08f); }
    }

    for (const Shot& q : s.shots) {
        const float k = std::min(1.f, q.t / std::max(0.05f, q.dur));
        const bool arc = q.kind == SHOT_BOMB || q.kind == SHOT_LAVA;
        const float x = q.x + (q.tx - q.x) * k, y = q.y + (q.ty - q.y) * k - (arc ? std::sin(k * 3.14159f) * 4.f : 0.f);
        const float size = std::max(1.3f, 12.f / px);
        if (q.kind == SHOT_STORM) {                 // tia sét gãy khúc
            sf::Vector2f p(q.x, q.y - 0.6f);
            for (int n = 1; n <= 6; n++) {
                sf::Vector2f e(q.x + (q.tx - q.x) * n / 6.f, q.y - 0.6f + (q.ty - q.y + 0.6f) * n / 6.f);
                if (n < 6) { e.x += noise(n, (int)(anim * 20)) - 0.5f; e.y += noise((int)(anim * 20), n) - 0.5f; }
                lines.append({p, sf::Color(230, 210, 255)}); lines.append({e, sf::Color(255, 250, 150)});
                p = e;
            }
        } else if (q.kind == SHOT_ARROW) {
            lines.append({{x, y}, sf::Color(245, 235, 200)});
            lines.append({{x - (q.tx - q.x) * 0.08f, y - (q.ty - q.y) * 0.08f}, sf::Color(120, 80, 40)});
        } else {
            sprite(art, q.kind == SHOT_ICE ? 27 : q.kind == SHOT_BOMB ? 25 : 26, x - size * 0.5f, y - size * 0.5f, size, size);
            for (int n = 1; n <= 3; n++) {          // vệt đuôi
                const float kk = std::max(0.f, k - n * 0.07f);
                const float tx = q.x + (q.tx - q.x) * kk, ty = q.y + (q.ty - q.y) * kk - (arc ? std::sin(kk * 3.14159f) * 4.f : 0.f);
                disc(rt, tx, ty, size * (0.2f - n * 0.04f), q.kind == SHOT_ICE ? sf::Color(180, 235, 255, 150 - n * 35) : sf::Color(255, 160, 50, 170 - n * 40));
            }
        }
    }
    for (const Effect& e : s.fx) {                  // mảnh vỡ bay ra từ vụ nổ
        if (e.type != Effect::EXPLOSION) continue;
        const float k = std::min(1.f, e.t / std::max(0.05f, e.ttl));
        for (int n = 0; n < 12; n++) {
            const float a = n * 0.5236f + noise((int)e.x, n), r = e.r * (0.4f + 1.4f * k) * (0.6f + noise(n, (int)e.y));
            disc(rt, e.x + std::cos(a) * r, e.y + std::sin(a) * r - std::sin(k * 3.14159f) * 1.2f, 0.18f * (1 - k) + 0.05f,
                 n % 3 ? sf::Color(255, 170, 40, (sf::Uint8)(255 * (1 - k))) : sf::Color(90, 80, 80, (sf::Uint8)(220 * (1 - k))));
        }
    }

    for (const Zone& z : s.zones) {
        const sf::Color ring = z.type == DIS_RAIN ? sf::Color(120, 190, 255) : z.type == DIS_DROUGHT ? sf::Color(240, 180, 60) :
                               z.type == DIS_PLAGUE ? sf::Color(140, 220, 90) : sf::Color(255, 120, 80);
        if (z.type == DIS_FLOOD) disc(rt, z.x, z.y, z.r, sf::Color(50, 130, 220, 100), sf::Color(200, 235, 255, 180), 0.3f);
        else if (z.type == DIS_DROUGHT) disc(rt, z.x, z.y, z.r, sf::Color(240, 170, 40, 60), ring, 0.2f);
        else if (z.type == DIS_PLAGUE) disc(rt, z.x, z.y, z.r, sf::Color(110, 190, 60, 55), ring, 0.2f);
        else if (z.type == DIS_TSUNAMI) {
            const float r = z.age * 7.f;
            disc(rt, z.x, z.y, r, sf::Color::Transparent, sf::Color(90, 170, 240, 190), 1.4f);
            for (int n = 0; n < 16; n++) centered(art, 30, z.x + std::cos(n * 0.3927f) * r, z.y + std::sin(n * 0.3927f) * r, 2.6f);
        }
        const int drops = (int)std::min(160.f, z.r * z.r);
        for (int n = 0; n < drops; n++) {
            const float a = noise(n, 3) * 6.28318f, r = z.r * std::sqrt(noise(n, 7)), x = z.x + std::cos(a) * r, y = z.y + std::sin(a) * r;
            const float p = std::fmod(anim * 1.8f + noise(n, 11), 1.f);
            if (z.type == DIS_RAIN) {
                lines.append({{x, y + p * 2 - 1.5f}, sf::Color(170, 215, 255, 220)});
                lines.append({{x - 0.25f, y + p * 2 - 0.7f}, sf::Color(170, 215, 255, 40)});
            } else if (z.type == DIS_PLAGUE && n % 12 == 0) centered(art, 31, x, y - p, 1.4f);
            else if (z.type == DIS_QUAKE && n % 5 == 0) centered(art, 29, x, y + 0.5f, 2.2f);
        }
        if (z.type == DIS_RAIN) for (int n = 0; n < 5; n++) centered(art, 28, z.x + std::cos(n * 1.26f) * z.r * 0.55f + std::sin(anim * 0.5f + n), z.y + std::sin(n * 1.26f) * z.r * 0.55f - 2, z.r * 0.6f);
        if (z.type == DIS_VOLCANO) for (int n = 0; n < 5; n++) {   // cột khói
            const float p = std::fmod(anim * 0.35f + n * 0.2f, 1.f);
            disc(rt, z.x + p * 3.f, z.y - p * 9.f, 1.f + p * 2.5f, sf::Color(70, 60, 60, (sf::Uint8)(180 * (1 - p))));
        }
    }
    rt.draw(lines);
    rt.draw(art, sf::RenderStates(&tex));

    // ---- Thanh tiến trình chiếm đóng ----
for (const Occupation& occ : s.occupations) {
    if (occ.progress <= 0.f) continue;
    const float x = occ.centerTile % s.map.w + 0.5f;
    const float y = occ.centerTile / s.map.w + 0.5f;
    const float w = 2.0f, h = 0.25f;
    sf::RectangleShape bg({w, h});
    bg.setPosition(x - w * 0.5f, y - 2.0f);
    bg.setFillColor(sf::Color(0, 0, 0, 180));
    rt.draw(bg);
    const Civ* att = s.civ(occ.attackerCiv);
    sf::Color c = att ? sf::Color(att->color.r, att->color.g, att->color.b) : sf::Color(255, 80, 80);
    sf::RectangleShape fg({w * std::clamp(occ.progress, 0.f, 1.f), h});
    fg.setPosition(x - w * 0.5f, y - 2.0f);
    fg.setFillColor(c);
    rt.draw(fg);
}

    const int se = frontier::season(s);             // sắc trời theo mùa
    const sf::Color tint = se == 3 ? sf::Color(210, 230, 255, 45) : se == 2 ? sf::Color(230, 150, 40, 24) : se == 1 ? sf::Color(255, 230, 120, 14) : sf::Color::Transparent;
    if (tint.a) {
        sf::RectangleShape veil({(float)s.map.w, (float)s.map.h});
        veil.setFillColor(tint);
        rt.draw(veil);
    }
}

sf::Vector2f shake(const Sim& s, float anim) {
    for (const Zone& z : s.zones)
        if (z.type == DIS_QUAKE) return {std::sin(anim * 63) * 0.35f * std::min(1.f, z.ttl), std::cos(anim * 47) * 0.35f * std::min(1.f, z.ttl)};
    return {0, 0};
}

}  // namespace frontier_draw
}  // namespace wb
