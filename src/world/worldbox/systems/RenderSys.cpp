#include "systems/FrontierSystem.hpp"
#include "systems/RenderFrontier.hpp"
#include "systems/RenderSys.hpp"
#include "core/AnimalDefs.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace wb {

namespace {

inline sf::Color lerpC(sf::Color a, sf::Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return sf::Color((sf::Uint8)(a.r + (b.r - a.r) * t), (sf::Uint8)(a.g + (b.g - a.g) * t), (sf::Uint8)(a.b + (b.b - a.b) * t), 255);
}
inline sf::Color shade(sf::Color c, float k) {
    return sf::Color((sf::Uint8)std::clamp(c.r * k, 0.f, 255.f), (sf::Uint8)std::clamp(c.g * k, 0.f, 255.f),
                     (sf::Uint8)std::clamp(c.b * k, 0.f, 255.f), c.a);
}

void quad(sf::VertexArray& va, float x, float y, float w, float h, sf::Color c) {
    va.append({{x, y}, c}); va.append({{x + w, y}, c}); va.append({{x, y + h}, c});
    va.append({{x + w, y}, c}); va.append({{x + w, y + h}, c}); va.append({{x, y + h}, c});
}
void tri(sf::VertexArray& va, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color col) {
    va.append({a, col}); va.append({b, col}); va.append({c, col});
}
void diamond(sf::VertexArray& va, float cx, float cy, float r, sf::Color c) {
    tri(va, {cx, cy - r}, {cx + r, cy}, {cx, cy + r}, c);
    tri(va, {cx, cy - r}, {cx, cy + r}, {cx - r, cy}, c);
}

void texturedQuad(sf::VertexArray& va, float x, float y, float w, float h,
                  float tx, float ty, float tw, float th, sf::Color tint = sf::Color::White) {
    va.append({{x, y}, tint, {tx, ty}});
    va.append({{x + w, y}, tint, {tx + tw, ty}});
    va.append({{x + w, y + h}, tint, {tx + tw, ty + th}});
    va.append({{x, y + h}, tint, {tx, ty + th}});
}

void clearConnectedBackground(sf::Image& image, int left, int top, int right, int bottom) {
    const sf::Color background = image.getPixel(left + 3, top + 3);
    const int width = right - left, height = bottom - top;
    std::vector<uint8_t> visited((size_t)width * height, 0);
    std::vector<int> pending;
    auto matchesBackground = [&](int x, int y) {
        const sf::Color pixel = image.getPixel(x, y);
        return std::abs((int)pixel.r - background.r) <= 24 &&
               std::abs((int)pixel.g - background.g) <= 24 &&
               std::abs((int)pixel.b - background.b) <= 24;
    };
    auto addIfBackground = [&](int x, int y) {
        if (x < left || x >= right || y < top || y >= bottom) return;
        const size_t index = (size_t)(y - top) * width + (x - left);
        if (visited[index] || !matchesBackground(x, y)) return;
        visited[index] = 1;
        pending.push_back((int)index);
    };
    for (int x = left; x < right; ++x) {
        addIfBackground(x, top); addIfBackground(x, bottom - 1);
    }
    for (int y = top; y < bottom; ++y) {
        addIfBackground(left, y); addIfBackground(right - 1, y);
    }
    while (!pending.empty()) {
        const int index = pending.back();
        pending.pop_back();
        const int x = left + index % width, y = top + index / width;
        sf::Color pixel = image.getPixel(x, y);
        pixel.a = 0;
        image.setPixel(x, y, pixel);
        addIfBackground(x - 1, y); addIfBackground(x + 1, y);
        addIfBackground(x, y - 1); addIfBackground(x, y + 1);
    }
}

void appendLine(sf::VertexArray& lines, sf::Vector2f from, sf::Vector2f to, sf::Color color) {
    lines.append({from, color});
    lines.append({to, color});
}

int buildingFrame(int type) {
    switch (type) {
        case BLD_TOWNHALL: return 7;
        case BLD_HOUSE: return 0;
        case BLD_STORAGE: return 4;
        case BLD_FARM: return 4;
        case BLD_RESEARCH: return 12;
        case BLD_WORKSHOP: return 11;
        case BLD_MARKET: return 6;
        case BLD_GARRISON: return 2;
        case BLD_CASTLE: return 3;
        case BLD_WATCHTOWER: return 1;
        case BLD_BARRACKS: return 2;
        case BLD_TERRACE: return 4;
        case BLD_PARLIAMENT: return 9;
        case BLD_GRANDMARKET: return 6;
        case BLD_SCHOOL: return 7;
        case BLD_HARBOR: return 8;
        case BLD_PLAZA: return 13;
        case BLD_ACADEMY: return 12;
        case BLD_FOUNDRY: return 11;
        case BLD_TEMPLE: return 18;
        case BLD_MONOLITH: return 17;
        case BLD_RITUALTENT: return 16;
        default: return -1;
    }
}

sf::Color resColor(int r) {
    switch (r) {
        case R_STONE: return {150, 150, 155};
        case R_GOLD: return {255, 214, 40};
        case R_IRON: return {170, 110, 90};
        case R_DIAMOND: return {120, 240, 255};
        case R_GEMS: return {230, 80, 200};
        case R_TITANIUM: return {200, 210, 255};
        case R_MEAT: return {190, 58, 48};
        case R_MILK: return {235, 240, 245};
        case R_BONES: return {220, 210, 180};
        case R_METAL: return {140, 150, 160};
        case R_SAND: return {220, 190, 120};
        case R_WHEAT: return {230, 190, 50};
        default: return {0, 0, 0};
    }
}

sf::Color bldWall(int t) {
    switch (t) {
        case BLD_FARM: case BLD_TERRACE: return {196, 178, 70};
        case BLD_HOUSE: return {214, 184, 140};
        case BLD_STORAGE: return {150, 110, 70};
        case BLD_TOWNHALL: return {235, 225, 200};
        case BLD_MARKET: case BLD_GRANDMARKET: case BLD_HARBOR: return {220, 150, 80};
        case BLD_RESEARCH: case BLD_ACADEMY: case BLD_SCHOOL: return {140, 170, 230};
        case BLD_WORKSHOP: case BLD_FOUNDRY: return {120, 120, 130};
        case BLD_GARRISON: case BLD_BARRACKS: case BLD_WATCHTOWER: case BLD_CASTLE: return {170, 170, 175};
        case BLD_TEMPLE: case BLD_MONOLITH: case BLD_RITUALTENT: return {240, 230, 160};
        default: return {225, 225, 225};   // Quốc hội, Quảng trường
    }
}

float hashf(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xffff) / 65535.0f;
}

}  // namespace

// ----------------------------------------------------------------------------- địa hình
void RenderSys::loadAssets(const std::string& assetDirectory) {
    const std::filesystem::path sources = std::filesystem::path(assetDirectory) / "sources";
    struct Sheet {
        const char* name;
        sf::Texture* texture;
        bool* loaded;
    } sheets[] = {
        {"environment.png", &environmentTex_, &hasEnvironment_},
        {"buildings.png", &buildingsTex_, &hasBuildings_},
        {"human.png", &humanTex_, &hasHuman_},
        {"mining.png", &miningTex_, &hasMining_},
        {"animals.png", &animalsTex_, &hasAnimals_},
        {"army.png", &armyTex_, &hasArmy_},
        {"sea.png", &seaTex_, &hasSea_},
        {"world.png", &worldTex_, &hasWorld_},
    };
    for (const Sheet& sheet : sheets) {
        const std::filesystem::path path = sources / sheet.name;
        *sheet.loaded = sheet.texture->loadFromFile(path.string());
        if (!*sheet.loaded) {
            std::fprintf(stderr, "Không tải được tài nguyên đồ họa: %s\n", path.string().c_str());
            continue;
        }
        sheet.texture->setSmooth(false);
    }
    if (hasArmy_) {
        sf::Image image = armyTex_.copyToImage();
        const int left = (int)(image.getSize().x * 0.095f);
        const int top = (int)(image.getSize().y * 0.108f);
        const int cellWidth = (int)(image.getSize().x - left) / 4;
        const int cellHeight = (int)(image.getSize().y - top) / 4;
        for (int row = 0; row < 4; ++row)
            for (int col = 0; col < 4; ++col)
                clearConnectedBackground(image, left + col * cellWidth + 5, top + row * cellHeight + 5,
                                         left + (col + 1) * cellWidth - 5, top + (row + 1) * cellHeight - 5);
        armyTex_.update(image);
    }
    if (hasSea_) {
        sf::Image image = seaTex_.copyToImage();
        const sf::Vector2u size = image.getSize();
        for (unsigned int y = 0; y < size.y; ++y)
            for (unsigned int x = 0; x < size.x; ++x) {
                sf::Color pixel = image.getPixel(x, y);
                if (pixel.r > 248 && pixel.g > 248 && pixel.b > 248) {
                    pixel.a = 0;
                    image.setPixel(x, y, pixel);
                }
            }
        seaTex_.update(image);
    }
}

sf::Color RenderSys::tileColor(const Sim& s, int x, int y) const {
    const WorldMap& m = s.map;
    const Tile& t = m.at(x, y);
    int h = t.height;
    sf::Color c;
    if (h < 0) {
        float d = std::min(1.0f, -h / 20.0f);
        c = lerpC({74, 150, 206}, {8, 38, 108}, d);
        if (h >= -5) c = lerpC(c, {120, 200, 220}, 0.35f);      // nước nông
        return c;
    }
    switch (t.biome) {
        case B_JUNGLE: c = {42, 128, 58}; break;
        case B_DESERT: c = {226, 200, 124}; break;
        case B_VOLCANIC: c = {112, 52, 44}; break;
        case B_TUNDRA: c = {214, 230, 240}; break;
        case B_MOUNTAIN: {
            c = lerpC({128, 120, 112}, {96, 92, 90}, (h - 70) / 20.0f);
            if (h >= 85) c = lerpC(c, {250, 250, 255}, (h - 84) / 12.0f);   // tuyết phủ đỉnh núi
            break;
        }
        default: c = {112, 174, 82}; break;
    }
    if (t.biome == B_VOLCANIC && hashf(x, y) > 0.93f) c = {220, 90, 30};   // vệt dung nham
    if (h <= 2 && t.biome != B_TUNDRA) c = lerpC(c, {236, 222, 160}, 0.45f);  // bờ cát
    // hillshade: ánh sáng từ Tây Bắc
    auto H = [&](int xx, int yy) { return (float)m.at(std::clamp(xx, 0, m.w - 1), std::clamp(yy, 0, m.h - 1)).height; };
    float diff = H(x - 1, y - 1) - H(x + 1, y + 1);
    float k = 0.88f + (h / 100.0f) * 0.22f + std::clamp(diff * 0.03f, -0.25f, 0.25f) + (hashf(x, y) - 0.5f) * 0.05f;
    c = shade(c, k);
    if ((int)s.feat.size() == m.count()) switch (s.feat[m.idx(x, y)]) {
        case FEAT_RIVER: case FEAT_BRIDGE: c = {70, 150, 215}; break;
        case FEAT_SWAMP: c = lerpC(c, {62, 90, 72}, 0.7f); break;
        case FEAT_HILL: c = lerpC(c, {150, 160, 90}, 0.45f); break;
        case FEAT_SACRED: c = lerpC(c, {60, 200, 170}, 0.45f); break;
        case FEAT_CORRUPT: c = lerpC(c, {120, 60, 140}, 0.55f); break;
        default: break;
    }
    if (t.resource == R_WOOD) c = lerpC(c, {24, 84, 36}, t.biome == B_TUNDRA ? 0.35f : 0.5f);   // rừng đậm màu
    return c;
}

void RenderSys::init(const Sim& s) {
    w_ = s.map.w; h_ = s.map.h;
    terrainImg_.create(w_, h_, sf::Color::Black);
    territoryImg_.create(w_, h_, sf::Color::Transparent);
    terrainTex_.create(w_, h_);
    territoryTex_.create(w_, h_);
    terrainTex_.setSmooth(false);
    territoryTex_.setSmooth(false);
    for (int y = 0; y < h_; y++)
        for (int x = 0; x < w_; x++) terrainImg_.setPixel(x, y, tileColor(s, x, y));
    terrainTex_.update(terrainImg_);
    refreshTerritory(s);
}

void RenderSys::refreshTerritory(const Sim& s) {
    const WorldMap& m = s.map;
    for (int y = 0; y < h_; y++)
        for (int x = 0; x < w_; x++) {
            int o = m.at(x, y).ownerCivId;
            if (!o || !s.civ(o)) { territoryImg_.setPixel(x, y, sf::Color::Transparent); continue; }
            const RGB& cc = s.civ(o)->color;
            bool edge = false;
            const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
            for (int d = 0; d < 4; d++) {
                int nx = x + ox[d], ny = y + oy[d];
                if (m.in(nx, ny) && m.at(nx, ny).ownerCivId != o) { edge = true; break; }
            }
            territoryImg_.setPixel(x, y, sf::Color(cc.r, cc.g, cc.b, edge ? 200 : 30));
        }
    territoryTex_.update(territoryImg_);
}

void RenderSys::flush(const Sim& sConst) {
    Sim& s = const_cast<Sim&>(sConst);    // chỉ xoá cờ dirty
    WorldMap& m = s.map;
    if (w_ != m.w || h_ != m.h) init(s);
    else if (m.dirtyAll) {
        for (int y = 0; y < h_; y++)
            for (int x = 0; x < w_; x++) terrainImg_.setPixel(x, y, tileColor(s, x, y));
        terrainTex_.update(terrainImg_);
        m.dirtyAll = false; m.dirty.clear();
        m.ownerDirty = true;
    } else if (!m.dirty.empty()) {
        for (int i : m.dirty) {
            int cx = i % w_, cy = i / w_;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++) {
                    int x = cx + dx, y = cy + dy;
                    if (x < 0 || y < 0 || x >= w_ || y >= h_) continue;
                    sf::Color c = tileColor(s, x, y);
                    terrainImg_.setPixel(x, y, c);
                    sf::Uint8 px[4] = {c.r, c.g, c.b, 255};
                    terrainTex_.update(px, 1, 1, x, y);
                }
        }
        m.dirty.clear();
    }
    if (m.ownerDirty) {
        terrAcc_ += 1;
        if (terrAcc_ >= 1) { refreshTerritory(s); m.ownerDirty = false; terrAcc_ = 0; }
    }
}

// ----------------------------------------------------------------------------- vẽ chính
void RenderSys::draw(sf::RenderTarget& rt, const Sim& s, const CameraCtrl& cam, const RenderOptions& opt, float anim) {
    if (!ready()) return;
    const WorldMap& m = s.map;
    sf::View view = cam.view();
    view.move(frontier_draw::shake(s, anim));
    rt.setView(view);

    // Bien bao quanh ban do thay cho khoang nen den; day cung la vung ngoai the gioi co the xem khi pan.
    sf::RectangleShape ocean(sf::Vector2f((float)m.w + 8.0f, (float)m.h + 8.0f));
    ocean.setPosition(-4.0f, -4.0f);
    ocean.setFillColor(sf::Color(24, 82, 143));
    rt.draw(ocean);

    sf::Sprite ground(terrainTex_);
    rt.draw(ground);

    int x0, y0, x1, y1;
    cam.visibleRect(x0, y0, x1, y1);
    const float px = cam.tilePx;
    sf::VertexArray terrainTiles(sf::Quads), environmentSprites(sf::Quads);
    sf::VertexArray miningSprites(sf::Quads), buildingSprites(sf::Quads), agentSprites(sf::Quads);
    sf::VertexArray soldierSprites(sf::Quads), seaSprites(sf::Quads), seaBuildingSprites(sf::Quads);
    sf::VertexArray weaponBehind(sf::Lines), weaponFront(sf::Lines), soldierGear(sf::Triangles), slashTrails(sf::Lines);
    sf::VertexArray animalSprites(sf::Quads), worldSprites(sf::Quads);

    if (hasEnvironment_ && px >= 5.0f) {
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const Tile& t = m.at(x, y);
                int row = -1;
                switch (t.biome) {
                    case B_PLAINS: row = 0; break;
                    case B_VOLCANIC: row = 1; break;
                    case B_DESERT: row = 2; break;
                    case B_JUNGLE: row = 3; break;
                    case B_TUNDRA: row = 4; break;
                    default: break;
                }
                if (row < 0 || t.height < 0) continue;
                const int col = static_cast<int>(hashf(x, y) * 10.0f);
                const float cellW = 1024.0f / 10.0f;
                const float tint = std::clamp(0.9f + t.height * 0.0015f, 0.82f, 1.05f);
                texturedQuad(terrainTiles, static_cast<float>(x), static_cast<float>(y), 1.0f, 1.0f,
                             col * cellW + 2.0f, row * 128.0f + 30.0f, cellW - 4.0f, 98.0f,
                             shade(sf::Color::White, tint));
            }
        sf::RenderStates terrainStates;
        terrainStates.texture = &environmentTex_;
        rt.draw(terrainTiles, terrainStates);
    }
    if (opt.territory) { sf::Sprite ter(territoryTex_); rt.draw(ter); }
    if (hasWorld_) frontier_draw::ground(rt, s, cam, worldTex_, anim);

    tri_.clear(); add_.clear(); lines_.clear();

    // ---- tài nguyên
    if (opt.resources && px >= 5.0f) {
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const Tile& t = m.at(x, y);
                if (!t.resource) continue;
                if (t.resource == R_WOOD) {
                    const int ft = (int)s.feat.size() == m.count() ? s.feat[m.idx(x, y)] : 0;
                    // Rừng thường: giữ hình cây của environment.png. Biome đặc biệt, rừng thiêng,
                    // đất nhiễm phép: dùng các biến thể trong world.png.
                    const bool special = ft == FEAT_SACRED || ft == FEAT_CORRUPT || t.biome != B_PLAINS;
                    if (hasWorld_ && (special || !hasEnvironment_)) {
                        const int kind = ft == FEAT_SACRED ? 6 : ft == FEAT_CORRUPT ? 7 : t.biome == B_JUNGLE ? (hashf(x, y) < 0.5f ? 4 : 1) :
                                         t.biome == B_TUNDRA ? 3 : (t.biome == B_DESERT || t.biome == B_VOLCANIC) ? 5 : (hashf(x, y) < 0.55f ? 0 : hashf(x, y) < 0.8f ? 1 : 2);
                        const float sz = 1.25f + hashf(y, x) * 0.45f, jx = (hashf(x + 7, y) - 0.5f) * 0.3f;
                        const float u = (kind % 8) * 64.f;
                        texturedQuad(worldSprites, x + 0.5f + jx - sz * 0.5f, y + 1.0f - sz, sz, sz, u, 0.f, 64.f, 64.f);
                    } else {
                        if (hasEnvironment_) {
                            constexpr int treeCol = 0;
                            constexpr int treeRow = 7;
                            const sf::Vector2u sheet = environmentTex_.getSize();
                            const float cellW = static_cast<float>(sheet.x) / 10.0f;
                            const float cellH = static_cast<float>(sheet.y) / 8.0f;
                            texturedQuad(environmentSprites, x - 0.28f, y - 0.72f, 1.56f, 1.72f,
                                         treeCol * cellW + 1.0f, treeRow * cellH, cellW - 2.0f, cellH);
                        } else {
                            sf::Color leaf = t.biome == B_JUNGLE ? sf::Color(20, 96, 40) : (t.biome == B_TUNDRA ? sf::Color(60, 110, 100) : sf::Color(34, 120, 50));
                            tri(tri_, {x + 0.5f, y + 0.08f}, {x + 0.12f, y + 0.82f}, {x + 0.88f, y + 0.82f}, leaf);
                            quad(tri_, x + 0.44f, y + 0.82f, 0.12f, 0.16f, sf::Color(96, 64, 36));
                        }
                    }
                } else if (t.resource == R_STONE && hasWorld_) {   // đá: vài viên nhỏ thay cho tảng phủ kín ô
                    const int kind = hashf(x, y) < 0.5f ? 0 : hashf(x, y) < 0.8f ? 1 : 2;
                    texturedQuad(worldSprites, x, y, 1.0f, 1.0f, kind * 64.f, 64.f, 64.f, 64.f);
                } else {
                    int frame = -1;
                    switch (t.resource) {
                        case R_STONE: frame = 0; break;
                        case R_IRON: frame = 3; break;
                        case R_GOLD: frame = 5; break;
                        case R_DIAMOND: frame = 10; break;
                        case R_TITANIUM: frame = 12; break;
                        case R_GEMS: frame = 8 + static_cast<int>(hashf(x, y) * 4.0f); break;
                        default: break;
                    }
                    if (hasMining_ && frame >= 0) {
                        const float size = 256.0f;
                        texturedQuad(miningSprites, x - 0.12f, y - 0.12f, 1.24f, 1.24f,
                                     (frame % 6) * size, (frame / 6) * size, size, size);
                    } else {
                        sf::Color rc = resColor(t.resource);
                        float pulse = (t.resource == R_TITANIUM || t.resource == R_DIAMOND) ? 0.5f + 0.5f * std::sin(anim * 3 + x * 0.7f + y) : 0;
                        diamond(tri_, x + 0.5f, y + 0.5f, 0.36f, shade(rc, 0.7f));
                        diamond(tri_, x + 0.5f, y + 0.5f, 0.24f, lerpC(rc, {255, 255, 255}, pulse * 0.6f));
                    }
                }
            }
    }

    if (hasWorld_ && worldSprites.getVertexCount()) { sf::RenderStates ws(&worldTex_); rt.draw(worldSprites, ws); }

    // ---- công trình
    if (opt.buildings && px >= 1.2f) {
        for (const Building& b : s.blds) {
            if (!b.alive) continue;
            int bx = b.tile % m.w, by = b.tile / m.w;
            if (bx < x0 - 2 || bx > x1 + 2 || by < y0 - 2 || by > y1 + 2) continue;
            const Civ* c = s.civ(b.civ);
            if (!c) continue;
            sf::Color cc(c->color.r, c->color.g, c->color.b);
            if (px < 4.0f) { quad(tri_, bx - 0.1f, by - 0.1f, 1.2f, 1.2f, b.done ? cc : shade(cc, 0.5f)); continue; }
            if (hasSea_ && px >= 5.0f && b.done &&
                (b.type == BLD_HARBOR || b.type == BLD_SHIPYARD || b.type == BLD_NAVAL_ACADEMY)) {
                const sf::Vector2u seaSize = seaTex_.getSize();
                float tx = seaSize.x * 0.82f, ty = seaSize.y * 0.43f;
                float tw = seaSize.x * 0.17f, th = seaSize.y * 0.24f;
                if (b.type == BLD_SHIPYARD) { tx = seaSize.x * 0.02f; tw = seaSize.x * 0.23f; }
                else if (b.type == BLD_NAVAL_ACADEMY) { tx = seaSize.x * 0.50f; tw = seaSize.x * 0.22f; }
                const float size = 2.0f;
                texturedQuad(seaBuildingSprites, bx + 0.5f - size * 0.65f, by + 0.5f - size * 0.75f,
                             size * 1.3f, size, tx, ty, tw, th);
                continue;
            }
            if (hasBuildings_ && px >= 5.0f && b.done) {
                const int frame = buildingFrame(b.type);
                if (frame >= 0) {
                    const float size = (b.type == BLD_CASTLE || b.type == BLD_PARLIAMENT ||
                                        b.type == BLD_MONOLITH || b.type == BLD_TOWNHALL) ? 2.0f : 1.65f;
                    const float cellW = 1024.0f / 5.0f;
                    texturedQuad(buildingSprites, bx + 0.5f - size * 0.58f, by + 0.5f - size * 0.78f,
                                 size * 1.16f, size * 1.56f,
                                 (frame % 5) * cellW, (frame / 5) * 256.0f, cellW, 256.0f);
                    continue;
                }
            }
            if (!b.done) {   // công trường: khung gỗ + thanh tiến độ
                float pr = b.progress / std::max(1.0f, s.cfg.blds[b.type].work);
                quad(tri_, bx + 0.1f, by + 0.1f, 0.8f, 0.8f, sf::Color(120, 90, 50, 150));
                quad(tri_, bx + 0.1f, by + 0.86f, 0.8f * pr, 0.1f, sf::Color(120, 255, 120));
                continue;
            }
            float sz = 1.0f, off = 0;
            if (b.type == BLD_CASTLE || b.type == BLD_PARLIAMENT || b.type == BLD_MONOLITH) { sz = 1.7f; off = -0.35f; }
            else if (b.type == BLD_TOWNHALL || b.type == BLD_TEMPLE || b.type == BLD_ACADEMY) { sz = 1.35f; off = -0.17f; }
            float X = bx + off, Y = by + off;
            sf::Color wall = bldWall(b.type);
            if (b.type == BLD_FARM || b.type == BLD_TERRACE) {
                quad(tri_, X + 0.04f, Y + 0.04f, 0.92f, 0.92f, wall);
                for (int k = 0; k < 3; k++) quad(tri_, X + 0.1f, Y + 0.2f + k * 0.27f, 0.8f, 0.08f, sf::Color(130, 150, 40));
                continue;
            }
            // thân + mái (màu quốc gia) + viền
            quad(tri_, X + 0.04f * sz, Y + 0.34f * sz, 0.92f * sz, 0.62f * sz, shade(wall, 0.8f));
            quad(tri_, X + 0.1f * sz, Y + 0.4f * sz, 0.8f * sz, 0.5f * sz, wall);
            tri(tri_, {X + 0.5f * sz, Y + 0.0f * sz}, {X - 0.02f * sz, Y + 0.42f * sz}, {X + 1.02f * sz, Y + 0.42f * sz}, cc);
            if (b.type == BLD_WATCHTOWER || b.type == BLD_CASTLE) quad(tri_, X + 0.42f * sz, Y + 0.5f * sz, 0.16f * sz, 0.26f * sz, sf::Color(40, 40, 50));
            if (b.hp < b.maxhp * 0.95f) {
                quad(tri_, bx, by + 1.02f, 1.0f, 0.1f, sf::Color(60, 0, 0));
                quad(tri_, bx, by + 1.02f, std::max(0.f, b.hp / b.maxhp), 0.1f, sf::Color(255, 70, 70));
            }
        }
    }

    // ---- lửa
    for (int i : m.fireList) {
        int x = i % m.w, y = i / m.w;
        if (x < x0 || x > x1 || y < y0 || y > y1) continue;
        float fl = 0.6f + 0.4f * std::sin(anim * 14 + x * 3.1f + y * 1.7f);
        quad(add_, x, y, 1, 1, sf::Color(255, (sf::Uint8)(110 + 60 * fl), 20, (sf::Uint8)(150 * fl + 40)));
        if (px >= 5) tri(add_, {x + 0.5f, y - 0.4f * fl}, {x + 0.15f, y + 0.9f}, {x + 0.85f, y + 0.9f}, sf::Color(255, 180, 40, 160));
    }

    // ---- cư dân
    if (opt.agents) {
        const Agents& A = s.ag;
        const float base = std::max(0.45f, 2.6f / px);
        for (size_t i = 0; i < A.size(); i++) {
            if (A.state[i] == S_INSIDE) continue;
            float x = A.x[i], y = A.y[i];
            if (x < x0 || x > x1 + 1 || y < y0 || y > y1 + 1) continue;
            const bool moving = !A.path[i].empty();
            int dir = 2;   // 0=up,1=right,2=down,3=left
            if (moving) {
                const int nextTile = A.path[i].front();
                const float dx = (nextTile % m.w) + 0.5f - x;
                const float dy = (nextTile / m.w) + 0.5f - y;
                dir = (std::abs(dx) > std::abs(dy)) ? (dx > 0 ? 1 : 3) : (dy > 0 ? 2 : 0);
            }
            float bob = 0.f, tilt = 0.f, sx = 1.f, sy = 1.f;
            if (moving) {
            const float t = anim * 10.0f + i * 1.31f;
            bob  = std::abs(std::sin(t)) * 0.10f;          // nhấp nhô
            tilt = std::sin(t) * 0.06f;                     // nghiêng nhẹ
            sx   = 1.0f + std::sin(t * 2.0f) * 0.06f;       // squash/stretch
            sy   = 1.0f - std::sin(t * 2.0f) * 0.06f;
}
            y -= bob;
            const Civ* c = s.civ(A.civ[i]);
            sf::Color civc = c ? sf::Color(c->color.r, c->color.g, c->color.b) : sf::Color(200, 200, 200);
            const RGB& rc = s.cfg.races[A.race[i]].color;
            bool child = A.age[i] < kAdultAge;
            float sz = base * (child ? 0.7f : 1.0f);
            bool soldier = A.role[i] == ROLE_SOLDIER;
            SoldierClass soldierClass = soldier ? (SoldierClass)A.soldierClass[i] : UNIT_NONE;
            if (soldier && soldierClass == UNIT_NONE) soldierClass = UNIT_INFANTRY;
            if (soldier && hasArmy_ && px >= 6.5f) {
                const sf::Vector2u sheet = armyTex_.getSize();
                const float startX = sheet.x * 0.095f, startY = sheet.y * 0.108f;
                const float cellW = (sheet.x - startX) / 4.0f, cellH = (sheet.y - startY) / 4.0f;
                const int classIndex = std::clamp((int)soldierClass - 1, 0, 3);
                const int raceIndex = std::clamp((int)A.race[i], 0, 3);
                const float cropWidths[4] = {0.43f, 0.43f, 0.46f, 0.72f};
                const float cropW = cellW * cropWidths[classIndex];
                const float txCenter = startX + (classIndex + 0.5f) * cellW;
                const float tx = txCenter - cropW * 0.5f;
                const float ty = startY + raceIndex * cellH + 8.0f;
                const float cropH = cellH - 16.0f;
                const float height = 1.55f * sy;
                const float width = height * cropW / cropH;
                float sourceX = tx, sourceW = cropW;
                if (dir == 3) { sourceX += sourceW; sourceW = -sourceW; }
                texturedQuad(soldierSprites, x - width * 0.5f, y - height * 0.78f,
                             width, height, sourceX, ty, sourceW, cropH);
            } else if (hasHuman_ && px >= 6.5f) {
                const int frame = child ? 0 : (A.age[i] < 18.0f ? 1 :
                                   soldier ? 3 : (A.role[i] == ROLE_SCHOLAR ? 4 : 2));
                const float cellW = 1024.0f / 5.0f;
                const float baseH = child ? 1.15f : 1.55f;
                const float height = baseH * sy;
                const float width  = baseH * 0.82f * sx;
                float tx = frame * cellW, tw = cellW;
                if (dir == 3) { tx += cellW; tw = -cellW; }   // lật khi đi trái
                texturedQuad(agentSprites, x - width * 0.5f, y - height * 0.78f, width, height,
                             tx, A.race[i] * 256.0f, tw, 256.0f);
            } else if (px < 6.0f) {
                quad(tri_, x - sz * sx * 0.5f, y - sz * sy * 0.5f, sz * sx, sz * sy, civc);
            } else {
                float w = sz * 0.8f * sx;
                float h = sz * 0.8f * sy;
                if (soldier) quad(tri_, x - w * 0.62f, y - h * 0.62f, w * 1.24f, h * 1.24f, sf::Color(20, 20, 20));
                quad(tri_, x - w * 0.5f, y - h * 0.5f, w, h, sf::Color(rc.r, rc.g, rc.b));
                quad(tri_, x - w * 0.5f, y - h * 0.95f, w, h * 0.35f, civc);
                if (A.buff[i] > 0) quad(add_, x - w * 0.8f, y - w * 0.8f, w * 1.6f, w * 1.6f, sf::Color(255, 220, 80, 70));
            }

            if (soldier) {
                const float face = dir == 3 ? -1.f : 1.f;
                const float phase = A.state[i] == S_FIGHT ?
                    std::clamp(1.f - A.cool[i] / 0.8f, 0.f, 1.f) : 0.f;
                const float angle = -0.85f + phase * 1.9f;
                const sf::Vector2f hand(x + face * 0.20f, y - 0.62f);
                const sf::Vector2f tip(hand.x + std::cos(angle) * 0.62f * face,
                                       hand.y + std::sin(angle) * 0.62f);
                sf::VertexArray& weaponLayer = phase > 0.35f ? weaponFront : weaponBehind;
                const WeaponType weapon = (WeaponType)A.weaponType[i];
                const WeaponType effectiveWeapon = weapon == WEAPON_NONE ?
                    (soldierClass == UNIT_ARCHER ? WEAPON_BOW : WEAPON_LONGSWORD) : weapon;
                if (effectiveWeapon == WEAPON_BOW) {
                    const sf::Vector2f bowTop(hand.x, hand.y - 0.3f);
                    const sf::Vector2f bowMid(hand.x + face * 0.12f, hand.y);
                    const sf::Vector2f bowBottom(hand.x, hand.y + 0.3f);
                    appendLine(weaponLayer, bowTop, bowMid, sf::Color(130, 82, 42));
                    appendLine(weaponLayer, bowMid, bowBottom, sf::Color(130, 82, 42));
                    appendLine(weaponLayer, bowTop, bowBottom, sf::Color(225, 210, 170));
                    const sf::Vector2f arrowTip(hand.x + face * 0.55f, hand.y);
                    appendLine(weaponLayer, hand, arrowTip, sf::Color(225, 220, 195));
                } else {
                    const sf::Vector2f grip(hand.x - face * 0.12f, hand.y + 0.12f);
                    appendLine(weaponLayer, grip, hand, sf::Color(130, 82, 42));
                    appendLine(weaponLayer, hand, tip, sf::Color(210, 220, 235));
                    appendLine(weaponLayer, {tip.x - face * 0.035f, tip.y - 0.04f},
                               {tip.x + face * 0.035f, tip.y + 0.04f}, sf::Color::White);
                    if (A.state[i] == S_FIGHT && phase > 0.35f && phase < 0.85f) {
                        const sf::Vector2f trail(hand.x + std::cos(angle - 0.35f) * 0.72f * face,
                                                 hand.y + std::sin(angle - 0.35f) * 0.72f);
                        appendLine(slashTrails, trail, tip, sf::Color(255, 235, 170, 170));
                    }
                }
                const sf::Color metal = A.armorTier[i] >= 5 ?
                    sf::Color(100, 205, 255, 210) : sf::Color(115, 125, 140, 180);
                quad(soldierGear, x - 0.18f, y - 0.77f, 0.36f, 0.22f, metal);
                if (soldierClass == UNIT_ROYAL_GUARD) {
                    tri(soldierGear, {x - face * 0.3f, y - 0.63f}, {x - face * 0.58f, y - 0.55f},
                        {x - face * 0.42f, y - 0.28f}, sf::Color(65, 105, 165, 230));
                    tri(soldierGear, {x - face * 0.3f, y - 0.63f}, {x - face * 0.42f, y - 0.28f},
                        {x - face * 0.18f, y - 0.46f}, sf::Color(45, 80, 135, 230));
                }
            }
            if (soldier && A.armorTier[i] >= 5) {
                float g = 0.6f + 0.4f * std::sin(anim * 5 + i);
                float gs = sz * 2.6f;
                quad(add_, x - gs * 0.5f, y - gs * 0.5f, gs, gs, sf::Color(90, 190, 255, (sf::Uint8)(70 * g)));
                quad(add_, x - sz * 0.5f, y - sz * 0.5f, sz, sz, sf::Color(170, 230, 255, (sf::Uint8)(120 * g)));
            }
            if (px >= 10 && A.hp[i] < s.cfg.races[A.race[i]].hp * 0.9f) {
                quad(tri_, x - 0.35f, y - 0.78f, 0.7f, 0.08f, sf::Color(60, 0, 0));
                quad(tri_, x - 0.35f, y - 0.78f, 0.7f * std::max(0.f, A.hp[i] / s.cfg.races[A.race[i]].hp), 0.08f, sf::Color(80, 255, 80));
            }
        }
        for (const NavalShip& ship : s.fleet) {
            const float size = std::max(1.8f, 5.5f / px);
            if (hasSea_) {
                const sf::Vector2u seaSize = seaTex_.getSize();
                const bool armored = ship.tier >= 3;
                const float tx = seaSize.x * (armored ? 0.27f : 0.02f);
                const float ty = seaSize.y * 0.07f;
                const float tw = seaSize.x * (armored ? 0.23f : 0.24f);
                const float th = seaSize.y * 0.24f;
                float textureX = tx, textureW = tw;
                if (!ship.path.empty() && ship.path.back() % m.w < (int)ship.x) {
                    textureX += textureW;
                    textureW = -textureW;
                }
                texturedQuad(seaSprites, ship.x - size * 0.65f, ship.y - size * 0.38f,
                             size * 1.3f, size * 0.65f, textureX, ty, textureW, th);
                const float cannonX = ship.x + size * 0.12f, cannonY = ship.y - size * 0.04f;
                appendLine(weaponFront, {cannonX, cannonY}, {cannonX + size * 0.28f, cannonY - size * 0.08f},
                           sf::Color(35, 40, 45, 230));
            } else {
                sf::Color color = s.civ(ship.civ) ?
                    sf::Color(s.civ(ship.civ)->color.r, s.civ(ship.civ)->color.g, s.civ(ship.civ)->color.b) :
                    sf::Color(90, 120, 150);
                quad(tri_, ship.x - size * 0.5f, ship.y - size * 0.2f, size, size * 0.4f, color);
            }
        }
        if (hasAnimals_ && px >= 5.0f) {
            for (const Animal& a : s.animals) {
                if (a.x < x0 || a.x > x1 + 1 || a.y < y0 || a.y > y1 + 1) continue;
                const AnimalDef& def = animalDef(a.kind);
                const float cw = 1024.f / 6.f, ch = 1024.f / 4.f;
                const float hop = def.habitat == Habitat::Water ? 0.f : std::abs(std::sin(anim * 7.0f + a.x * 1.31f + a.y * 0.73f)) * 0.16f;
                const float w = 1.1f * def.size, h = 1.7f * def.size;
                texturedQuad(animalSprites, a.x - w * 0.5f, a.y - h * 0.62f - hop, w, h,
                             (def.sprite % 6) * cw, (def.sprite / 6) * ch, cw, ch);
            }
        }
    }

    // ---- bão tuyết
    for (const Storm& st : s.storms) {
        sf::CircleShape cs(st.r, 48);
        cs.setOrigin(st.r, st.r); cs.setPosition(st.x, st.y);
        cs.setFillColor(sf::Color(225, 240, 255, 60));
        cs.setOutlineColor(sf::Color(255, 255, 255, 130)); cs.setOutlineThickness(0.3f);
        rt.draw(cs);
        for (int k = 0; k < 40; k++) {
            float a = hashf(k, 7) * 6.283f + anim * 0.6f, r = std::sqrt(hashf(k, 13)) * st.r;
            float fx = st.x + std::cos(a) * r, fy = st.y + std::fmod(hashf(k, 3) * st.r * 2 + anim * 6, st.r * 2) - st.r;
            quad(add_, fx, fy, 0.35f, 0.35f, sf::Color(255, 255, 255, 190));
        }
    }

    // ---- hải lưu: mũi tên chỉ hướng dòng chảy (sáng hơn ở dòng mạnh)
    if (opt.currents && s.currents.enabled) {
        sf::VertexArray arrows(sf::Lines);
        const int step = std::max(3, (int)std::round(30.0f / px));
        for (int y = (y0 / step) * step; y <= y1; y += step)
            for (int x = (x0 / step) * step; x <= x1; x += step) {
                if (!m.in(x, y) || m.at(x, y).height >= -1) continue;
                const Flow f = s.currents.flow(x + 0.5f, y + 0.5f, s.time);
                const float mag = std::sqrt(f.x * f.x + f.y * f.y);
                if (mag < 0.08f) continue;
                const float len = step * (0.35f + 0.55f * mag);
                const float ux = f.x / mag, uy = f.y / mag;
                const float sx = x + 0.5f - ux * len * 0.5f, sy = y + 0.5f - uy * len * 0.5f, ex = sx + ux * len, ey = sy + uy * len;
                const float pulse = 0.65f + 0.35f * std::sin(anim * 2.5f - (x * ux + y * uy) * 0.6f);
                const sf::Color c(210, 245, 255, (sf::Uint8)(60 + 170 * mag * pulse));
                const float hx = -ux * len * 0.3f, hy = -uy * len * 0.3f;
                arrows.append({{sx, sy}, c}); arrows.append({{ex, ey}, c});
                arrows.append({{ex, ey}, c}); arrows.append({{ex + hx - hy * 0.55f, ey + hy + hx * 0.55f}, c});
                arrows.append({{ex, ey}, c}); arrows.append({{ex + hx + hy * 0.55f, ey + hy - hx * 0.55f}, c});
            }
        rt.draw(arrows);
    }

    if (hasEnvironment_) {
        sf::RenderStates states;
        states.texture = &environmentTex_;
        rt.draw(environmentSprites, states);
    }
    if (hasMining_) {
        sf::RenderStates states;
        states.texture = &miningTex_;
        rt.draw(miningSprites, states);
    }
    if (hasBuildings_) {
        sf::RenderStates states;
        states.texture = &buildingsTex_;
        rt.draw(buildingSprites, states);
    }
    if (hasSea_) {
        sf::RenderStates states;
        states.texture = &seaTex_;
        rt.draw(seaBuildingSprites, states);
    }
    rt.draw(weaponBehind);
    if (hasHuman_) {
        sf::RenderStates states;
        states.texture = &humanTex_;
        rt.draw(agentSprites, states);
    }
    if (hasArmy_) {
        sf::RenderStates states;
        states.texture = &armyTex_;
        rt.draw(soldierSprites, states);
    }
    if (hasAnimals_) {
        sf::RenderStates states;
        states.texture = &animalsTex_;
        rt.draw(animalSprites, states);
    }
    if (hasSea_) {
        sf::RenderStates states;
        states.texture = &seaTex_;
        rt.draw(seaSprites, states);
    }
    rt.draw(tri_);
    rt.draw(soldierGear);
    rt.draw(weaponFront);
    rt.draw(add_, sf::BlendAdd);
    rt.draw(slashTrails, sf::BlendAdd);

    // ---- thiên thạch đang rơi + hiệu ứng
    for (const Meteor& mt : s.meteors) {
        float k = std::min(1.f, mt.t);
        sf::Vector2f head(mt.x + k * 10, mt.y - k * 22);
        lines_.append({{head.x, head.y}, sf::Color(255, 200, 80)});
        lines_.append({{mt.x, mt.y}, sf::Color(255, 90, 20, 0)});
        sf::CircleShape c(0.6f); c.setOrigin(0.6f, 0.6f); c.setPosition(head); c.setFillColor(sf::Color(255, 180, 60));
        rt.draw(c);
        sf::CircleShape tgt(1.5f, 24); tgt.setOrigin(1.5f, 1.5f); tgt.setPosition(mt.x, mt.y);
        tgt.setFillColor(sf::Color::Transparent); tgt.setOutlineThickness(0.15f); tgt.setOutlineColor(sf::Color(255, 80, 40, 160));
        rt.draw(tgt);
    }
    for (const Effect& e : s.fx) {
        float k = e.t / e.ttl;
if (e.type == Effect::LIGHTNING) {
    const float fade = std::pow(1.0f - k, 1.5f);
    const sf::Uint8 alpha = (sf::Uint8)(255.0f * fade);
    if (alpha < 4) continue;

    const int seed = (int)(e.x * 13.0f + e.y * 7.0f);
    const int flick = (int)(e.t * 24.0f);
    const float topY = e.y - 40.0f;
    const float botY = e.y + 0.5f;
    const int segs = 10;

    sf::Vector2f prev(e.x, topY);
    for (int seg = 1; seg <= segs; seg++) {
        const float tt = (float)seg / segs;
        const float jitter = (hashf(seg + seed, flick) - 0.5f) * 3.2f * (1.0f - tt * 0.5f);
        sf::Vector2f cur(e.x + jitter, topY + (botY - topY) * tt);

        // glow xanh nhạt
        lines_.append({prev, sf::Color(120, 180, 255, (sf::Uint8)(alpha * 0.35f))});
        lines_.append({cur,  sf::Color(120, 180, 255, (sf::Uint8)(alpha * 0.35f))});
        // lõi trắng
        lines_.append({prev, sf::Color(255, 255, 240, alpha)});
        lines_.append({cur,  sf::Color(255, 255, 240, alpha)});

        prev = cur;
    }

    // vòng sáng tại điểm chạm đất
    const float r = 1.2f + 0.8f * (1.0f - k);
    sf::CircleShape ring(r, 20);
    ring.setOrigin(r, r);
    ring.setPosition(e.x, botY);
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineColor(sf::Color(180, 220, 255, (sf::Uint8)(alpha * 0.9f)));
    ring.setOutlineThickness(0.18f);
    rt.draw(ring);

    // glow nền (additive)
    const float glowR = 2.5f + 2.0f * (1.0f - k);
    quad(add_, e.x - glowR, topY, glowR * 2.0f, (botY - topY) + glowR,
         sf::Color(120, 180, 255, (sf::Uint8)(alpha * 0.15f)));

        } else if (e.type == Effect::EXPLOSION || e.type == Effect::BLESS) {
            float r = e.r * (e.type == Effect::EXPLOSION ? std::sqrt(k) * 1.3f : k);
            sf::CircleShape c(r, 40);
            c.setOrigin(r, r); c.setPosition(e.x, e.y);
            if (e.type == Effect::EXPLOSION) { c.setFillColor(sf::Color(255, 150, 40, (sf::Uint8)(160 * (1 - k)))); c.setOutlineColor(sf::Color(255, 240, 160, (sf::Uint8)(255 * (1 - k)))); }
            else { c.setFillColor(sf::Color(255, 240, 150, (sf::Uint8)(70 * (1 - k)))); c.setOutlineColor(sf::Color(255, 230, 100, (sf::Uint8)(220 * (1 - k)))); }
            c.setOutlineThickness(0.25f);
            rt.draw(c);
        }
    }
    rt.draw(lines_);
    if (hasWorld_) frontier_draw::actors(rt, s, cam, worldTex_, anim);
    rt.setView(rt.getDefaultView());
}

void RenderSys::drawBrush(sf::RenderTarget& rt, sf::Vector2f world, float radius, sf::Color color) {
    sf::CircleShape c(radius + 0.5f, 48);
    c.setOrigin(radius + 0.5f, radius + 0.5f);
    c.setPosition(world);
    c.setFillColor(sf::Color(color.r, color.g, color.b, 35));
    c.setOutlineColor(color);
    c.setOutlineThickness(0.15f);
    rt.draw(c);
}

}  // namespace wb
