#include "systems/TerrainGen.hpp"

#include <queue>

#include "FastNoiseLite.h"
#include "systems/BuildSystem.hpp"

namespace wb {
namespace terrain {

uint8_t resourceMaxHp(uint8_t res) {
    switch (res) {
        case R_WOOD: return 16;
        case R_STONE: return 60;
        case R_GOLD: return 40;
        case R_IRON: return 50;
        case R_DIAMOND: return 30;
        case R_GEMS: return 30;
        case R_TITANIUM: return 25;
        default: return 0;
    }
}

void placeResource(Tile& t, uint8_t res) {
    t.resource = res;
    t.resourceHp = resourceMaxHp(res);
}

bool consumeResource(Tile& t) {
    if (t.resource == R_NONE) return false;
    if (t.resourceHp > 0) --t.resourceHp;
    if (t.resourceHp != 0) return false;
    t.resource = R_NONE;
    return true;
}

// Xác suất xuất hiện theo quy tắc ở mục 2.2 của bản kế hoạch.
uint8_t rollResource(Sim& s, int i, float dm, bool nearWater) {
    const Tile& t = s.map.tiles[i];
    if (t.height < 0) return R_NONE;
    Rng& r = s.rng;
    float p = r.f();
    int h = t.height;
    float acc = 0;
    auto hit = [&](float prob) { acc += prob * dm; return p < acc; };

    // Titanium: độ cao > 85 hoặc sâu trong Đá lửa
    if (h > 85 && hit(0.012f)) return R_TITANIUM;
    if (t.biome == B_VOLCANIC && hit(0.025f)) return R_TITANIUM;
    // Kim cương: độ cao > 80 hoặc Đá lửa
    if (h > 80 && hit(0.015f)) return R_DIAMOND;
    if (t.biome == B_VOLCANIC && hit(0.03f)) return R_DIAMOND;
    // Vàng: gần sông/hồ, độ cao 40-80
    if (nearWater && h >= 40 && h <= 80 && hit(0.02f)) return R_GOLD;
    if (h >= 50 && h <= 80 && hit(0.004f)) return R_GOLD;
    // Sắt: độ cao 30-75, vùng núi
    if (h >= 30 && h <= 75 && (t.biome == B_MOUNTAIN || h >= 50) && hit(0.03f)) return R_IRON;
    // Đá quý: Sa mạc, Băng giá, hang núi
    if ((t.biome == B_DESERT || t.biome == B_TUNDRA) && hit(0.02f)) return R_GEMS;
    if (t.biome == B_MOUNTAIN && hit(0.012f)) return R_GEMS;
    // Đá: Đất thường, chân núi, núi
    if (t.biome == B_MOUNTAIN && hit(0.05f)) return R_STONE;
    if (t.biome == B_PLAINS && h >= 35 && hit(0.025f)) return R_STONE;
    if (t.biome == B_PLAINS && hit(0.008f)) return R_STONE;
    // Gỗ / cây
    switch (t.biome) {
        case B_JUNGLE: if (hit(0.36f)) return R_WOOD; break;
        case B_PLAINS: if (hit(0.09f)) return R_WOOD; break;
        case B_TUNDRA: if (hit(0.035f)) return R_WOOD; break;     // cây thông thưa
        case B_DESERT: if (hit(0.002f)) return R_WOOD; break;     // gần như không có
        case B_MOUNTAIN: if (h < 55 && hit(0.02f)) return R_WOOD; break;
        default: break;
    }
    return R_NONE;
}

static void rankNormalize(std::vector<float>& v) {
    std::vector<int> order(v.size());
    for (size_t i = 0; i < v.size(); i++) order[i] = (int)i;
    std::sort(order.begin(), order.end(), [&](int a, int b) { return v[a] < v[b]; });
    const float inv = 1.0f / (float)(v.size() - 1);
    for (size_t k = 0; k < order.size(); k++) v[order[k]] = (float)k * inv;
}

void generate(Sim& s, uint64_t seed, WorldLayout layout) {
    WorldMap& m = s.map;
    const int W = m.w, H = m.h, N = W * H;
    Rng rng(seed * 7919 + 13);

    FastNoiseLite nh(( int)(seed & 0x7fffffff)), nt((int)((seed * 31 + 7) & 0x7fffffff)), nm((int)((seed * 131 + 11) & 0x7fffffff));
    const float freq = 2.8f / (float)W;
    nh.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    nh.SetFractalType(FastNoiseLite::FractalType_FBm);
    nh.SetFractalOctaves(6); nh.SetFrequency(freq); nh.SetFractalGain(0.5f);
    nt.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
    nt.SetFractalType(FastNoiseLite::FractalType_FBm);
    nt.SetFractalOctaves(4); nt.SetFrequency(freq * 1.2f);
    nm.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    nm.SetFractalType(FastNoiseLite::FractalType_FBm);
    nm.SetFractalOctaves(4); nm.SetFrequency(freq * 1.4f);
    FastNoiseLite islandNoise((int)((seed * 313 + 19) & 0x7fffffff));
    islandNoise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    islandNoise.SetFractalType(FastNoiseLite::FractalType_FBm);
    islandNoise.SetFractalOctaves(4); islandNoise.SetFrequency(freq * 3.2f);

    // ---- Lớp 1: Height (+ mặt nạ đảo để rìa bản đồ là đại dương)
    std::vector<float> hv(N), tv(N), mv(N);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            float v = nh.GetNoise((float)x, (float)y);
            float dx = (x / (float)W - 0.5f) * 2.0f, dy = (y / (float)H - 0.5f) * 2.0f;
            float d = std::sqrt(dx * dx + dy * dy);
            const float edge = std::pow(std::min(1.0f, d), 3.0f) * 0.85f;
            float shape = -edge;
            switch (layout) {
                case WorldLayout::CircularIsland:
                    shape -= std::max(0.0f, d - 0.68f) * 2.2f;
                    break;
                case WorldLayout::FourContinents: {
                    const float centers[4][2] = {{0, -0.58f}, {0.58f, 0}, {0, 0.58f}, {-0.58f, 0}};
                    float peak = 0.0f;
                    for (const auto& center : centers) {
                        const float ox = dx - center[0], oy = dy - center[1];
                        peak = std::max(peak, std::exp(-(ox * ox + oy * oy) / 0.20f));
                    }
                    shape += 1.35f * peak;
                    break;
                }
                case WorldLayout::Archipelago:
                    shape += islandNoise.GetNoise((float)x, (float)y) * 0.65f - edge * 0.35f;
                    break;
                case WorldLayout::Ring: {
                    const float ring = (d - 0.56f) / 0.15f;
                    const float center = d / 0.28f;
                    shape += 1.7f * std::exp(-ring * ring) - 1.2f * std::exp(-center * center) - edge * 0.4f;
                    break;
                }
                case WorldLayout::TwinContinents: {
                    const float left = (dx + 0.48f) * (dx + 0.48f) + dy * dy;
                    const float right = (dx - 0.48f) * (dx - 0.48f) + dy * dy;
                    shape += 1.15f * std::max(std::exp(-left / 0.48f), std::exp(-right / 0.48f));
                    shape -= 0.7f * std::exp(-(dx * dx) / 0.06f);
                    break;
                }
                case WorldLayout::Greatland:
                case WorldLayout::Count:
                default:
                    break;
            }
            v += shape;
            hv[i] = v;
        }
    std::vector<float> sorted = hv;
    std::sort(sorted.begin(), sorted.end());
    const float vmin = sorted.front(), vmax = sorted.back();
    const float tw = sorted[(size_t)(N * 0.35)];     // ~35% là nước
    const float tm = sorted[(size_t)(N * 0.91)];     // ~9% là núi (h > 70)

    for (int i = 0; i < N; i++) {
        float v = hv[i], hh;
        if (v < tw) hh = -20.0f + 19.0f * (v - vmin) / std::max(1e-6f, tw - vmin) - 0.5f;   // [-20.5, -1.5]
        else if (v < tm) hh = 70.0f * (v - tw) / std::max(1e-6f, tm - tw);               // [0,70]
        else hh = 71.0f + 29.0f * (v - tm) / std::max(1e-6f, vmax - tm);                 // [71,100]
        int hi = (int)std::lround(hh);
        if (v < tw) hi = std::min(hi, -1);
        else hi = std::max(hi, 0);
        m.tiles[i].height = (int8_t)std::clamp(hi, -20, 100);
    }

    // ---- Lớp 2 & 3: Temperature, Moisture
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            int i = y * W + x;
            float lat = std::abs(y / (float)H - 0.5f) * 2.0f;                // 0 xích đạo .. 1 cực
            float t = (1.0f - lat * 0.75f) + nt.GetNoise((float)x, (float)y) * 0.55f;
            if (m.tiles[i].height > 0) t -= m.tiles[i].height / 100.0f * 0.25f;
            tv[i] = t;
            mv[i] = nm.GetNoise((float)x, (float)y);
        }
    rankNormalize(tv);
    rankNormalize(mv);

    // vùng "điểm nóng" núi lửa
    struct Hot { float x, y, r; };
    std::vector<Hot> hot;
    for (int k = 0, tries = 0; k < std::max(3, W / 64) && tries < 200; tries++) {
        int x = rng.range(W / 8, W - W / 8), y = rng.range(H / 8, H - H / 8);
        int h = m.tiles[y * W + x].height;
        if (h >= 5 && h <= 60) { hot.push_back({(float)x, (float)y, rng.rf(W / 40.0f, W / 22.0f)}); k++; }
    }

    // ---- Phân loại biome
    for (int i = 0; i < N; i++) {
        Tile& t = m.tiles[i];
        t.resource = R_NONE; t.resourceHp = 0; t.ownerCivId = 0; t.buildingId = 0;
        if (t.height < 0) { t.biome = B_WATER; continue; }
        if (t.height > 70) { t.biome = B_MOUNTAIN; continue; }
        float tt = tv[i], mm = mv[i];
        uint8_t b = B_PLAINS;
        if (tt < 0.16f) b = B_TUNDRA;
        else if (tt > 0.90f && mm < 0.30f) b = B_VOLCANIC;
        else if (tt > 0.55f && mm < 0.38f) b = B_DESERT;
        else if (tt > 0.55f && mm > 0.60f) b = B_JUNGLE;
        int x = i % W, y = i / W;
        for (auto& hs : hot) {
            float dx = x - hs.x, dy = y - hs.y;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < hs.r && rng.f() < 1.0f - d / hs.r + 0.15f) b = B_VOLCANIC;
        }
        t.biome = b;
    }

    // ---- Khoảng cách tới nước (BFS tối đa 4 ô) để rải vàng gần sông/hồ
    std::vector<uint8_t> dw(N, 255);
    std::queue<int> q;
    for (int i = 0; i < N; i++) if (m.tiles[i].height < 0) { dw[i] = 0; q.push(i); }
    while (!q.empty()) {
        int c = q.front(); q.pop();
        if (dw[c] >= 4) continue;
        int cx = c % W, cy = c / W;
        const int ox[4] = {1, -1, 0, 0}, oy[4] = {0, 0, 1, -1};
        for (int d = 0; d < 4; d++) {
            int nx = cx + ox[d], ny = cy + oy[d];
            if (nx < 0 || ny < 0 || nx >= W || ny >= H) continue;
            int ni = ny * W + nx;
            if (dw[ni] == 255) { dw[ni] = dw[c] + 1; q.push(ni); }
        }
    }

    // ---- Tài nguyên
    s.rng = Rng(seed * 104729 + 5);
    for (int i = 0; i < N; i++) {
        uint8_t r = rollResource(s, i, 1.0f, dw[i] <= 4);
        if (r) placeResource(m.tiles[i], r);
    }
    m.dirtyAll = true;
    m.ownerDirty = true;
}

void refreshTile(Sim& s, int i) {
    Tile& t = s.map.tiles[i];
    if (t.height < 0) {
        if (t.biome != B_WATER) {
            t.biome = B_WATER;
            t.resource = R_NONE; t.resourceHp = 0;
        }
        if (s.map.bldAt[i] >= 0) buildsys::destroy(s, s.map.bldAt[i], 0);
        t.ownerCivId = 0;
        s.map.fire[i] = 0;
    } else if (t.height > 70) {
        if (t.biome != B_MOUNTAIN) { t.biome = B_MOUNTAIN; if (t.resource == R_WOOD) t.resource = R_NONE; }
    } else if (t.biome == B_WATER || t.biome == B_MOUNTAIN) {
        t.biome = B_PLAINS;
    }
    s.map.markDirty(i);
    s.map.ownerDirty = true;
}

}  // namespace terrain
}  // namespace wb
