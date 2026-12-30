#include "systems/AnimalSystem.hpp"

#include <algorithm>
#include <cmath>

namespace wb {
namespace animalsys {
namespace {

float hash01(uint32_t a, uint32_t b) {
    uint32_t h = a * 374761393u + b * 668265263u + 0x9E3779B9u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777216.0f;
}

constexpr float kSlow = 0.5f;          // chu kỳ suy nghĩ chậm (giây): săn mồi, trốn chạy, sinh sản
constexpr int kMaxAnimals = 2500;
constexpr int kWildCapPerKind = 160;

bool isPredator(const AnimalDef& d) { return d.diet == Diet::Carnivore; }

// Mồi của kẻ săn mồi: cùng môi trường, ăn cỏ (đại bàng chỉ bắt con nhỏ).
bool isPrey(const AnimalDef& hunter, int hunterKind, const AnimalDef& prey) {
    if (prey.diet != Diet::Herbivore) return false;
    if (hunter.habitat == Habitat::Water) return prey.habitat == Habitat::Water;
    if (prey.habitat == Habitat::Water) return false;
    if (hunterKind == 17) return prey.maxHp <= 14.f;          // đại bàng
    if (hunterKind == 22 || hunterKind == 14) return prey.maxHp <= 10.f;   // rắn, kỳ nhông
    return true;
}

struct Grid {
    static constexpr int kCell = 6;
    int cw = 0, ch = 0;
    std::vector<int32_t> start, items;
    void build(const std::vector<Animal>& an, int W, int H) {
        cw = (W + kCell - 1) / kCell; ch = (H + kCell - 1) / kCell;
        start.assign((size_t)cw * ch + 1, 0);
        items.resize(an.size());
        std::vector<int32_t> cellOf(an.size());
        for (size_t i = 0; i < an.size(); i++) {
            int cx = std::clamp((int)(an[i].x / kCell), 0, cw - 1), cy = std::clamp((int)(an[i].y / kCell), 0, ch - 1);
            cellOf[i] = cy * cw + cx;
            start[cellOf[i] + 1]++;
        }
        for (size_t c = 0; c + 1 < start.size(); c++) start[c + 1] += start[c];
        std::vector<int32_t> fill(start.begin(), start.end() - 1);
        for (size_t i = 0; i < an.size(); i++) items[fill[cellOf[i]]++] = (int32_t)i;
    }
    template <class F> void query(float x, float y, float r, F&& f) const {
        int x0 = std::max(0, (int)((x - r) / kCell)), x1 = std::min(cw - 1, (int)((x + r) / kCell));
        int y0 = std::max(0, (int)((y - r) / kCell)), y1 = std::min(ch - 1, (int)((y + r) / kCell));
        for (int cy = y0; cy <= y1; cy++)
            for (int cx = x0; cx <= x1; cx++) {
                int c = cy * cw + cx;
                for (int k = start[c]; k < start[c + 1]; k++) f(items[k]);
            }
    }
};

void removeSwap(std::vector<Animal>& v, int i) {
    if ((size_t)i != v.size() - 1) v[i] = v.back();
    v.pop_back();
}

}  // namespace

bool canStand(const Sim& s, const AnimalDef& d, float x, float y) {
    if (!s.inMap(x, y)) return false;
    const int t = s.tileOf(x, y);
    const int h = s.map.tiles[t].height;
    switch (d.habitat) {
        case Habitat::Air: return true;
        case Habitat::Water: return h < -1;
        case Habitat::Shore: return h >= -4 && h <= 3;
        case Habitat::Land: default: return h >= 0 && h < 88 && s.map.bldAt[t] < 0;
    }
}

int spawn(Sim& s, int kind, float x, float y, int civ, float age) {
    const AnimalDef& d = animalDef(kind);
    if (!canStand(s, d, x, y) || (int)s.animals.size() >= kMaxAnimals) return -1;
    Animal a;
    a.x = x; a.y = y; a.kind = (uint8_t)std::clamp(kind, 0, kAnimalKinds - 1);
    a.civ = (uint8_t)civ; a.age = age; a.hp = d.maxHp;
    s.animals.push_back(a);
    return (int)s.animals.size() - 1;
}

int count(const Sim& s, int kind) {
    int n = 0;
    for (const Animal& a : s.animals) n += a.kind == kind;
    return n;
}

void seedWild(Sim& s) {
    s.animals.clear();
    const int target = std::clamp(s.map.count() / 220, 60, 1400);
    float totalW[B_COUNT] = {0};
    for (int b = 0; b < B_COUNT; b++)
        for (int k = 0; k < kAnimalKinds; k++) {
            const AnimalDef& d = animalDef(k);
            if (!d.domestic && (d.biomeMask & biomeBit(b))) totalW[b] += d.weight;
        }
    for (int tries = 0, placed = 0; tries < target * 30 && placed < target; tries++) {
        const int x = s.rng.range(0, s.map.w), y = s.rng.range(0, s.map.h);
        const Tile& t = s.map.at(x, y);
        // vùng nước: cá/cá mập (bioma nước) — vùng đất: theo bioma
        const int biome = t.height < -1 ? (int)B_WATER : (int)t.biome;
        if (totalW[biome] <= 0) continue;
        float pick = s.rng.f() * totalW[biome];
        int kind = -1;
        for (int k = 0; k < kAnimalKinds && kind < 0; k++) {
            const AnimalDef& d = animalDef(k);
            if (d.domestic || !(d.biomeMask & biomeBit(biome))) continue;
            if ((pick -= d.weight) <= 0) kind = k;
        }
        if (kind < 0) continue;
        const AnimalDef& d = animalDef(kind);
        if (d.habitat == Habitat::Water && kind == 19 && t.height > -6) continue;   // cá mập ở nước sâu
        if (spawn(s, kind, x + s.rng.f(), y + s.rng.f(), 0, s.rng.rf(10.f, d.lifespan * 0.5f)) >= 0) placed++;
    }
}

void update(Sim& s, float dt) {
    auto& an = s.animals;
    if (an.empty()) { s.tAnimal = 0; return; }
    if (s.animalVel.size() != an.size()) s.animalVel.assign(an.size(), Flow{});

    // ---- chuyển động mỗi tick
    for (int i = 0; i < (int)an.size(); i++) {
        Animal& a = an[i];
        const AnimalDef& d = animalDef(a.kind);
        a.age += dt;
        Flow v = s.animalVel[i];
        float speed;
        if (v.x != 0.f || v.y != 0.f) {                    // đang bỏ chạy / rượt mồi
            const float m = std::sqrt(v.x * v.x + v.y * v.y);
            speed = d.speed * m;
            v.x /= m; v.y /= m;
        } else {
            const uint32_t phase = (uint32_t)(s.time * 0.25 + i * 0.37);
            if (hash01((uint32_t)i + 17u, phase) < 0.35f) continue;   // đứng nghỉ
            const float ang = hash01((uint32_t)i, phase) * 6.2831853f;
            v = {std::cos(ang), std::sin(ang)};
            speed = d.speed * 0.45f;
            if (a.civ > 0) {                                           // gia súc không đi quá xa thủ đô
                const Civ* c = s.civ(a.civ);
                if (c && c->alive && c->capital >= 0) {
                    const float dx = (c->capital % s.map.w) - a.x, dy = (c->capital / s.map.w) - a.y;
                    if (dx * dx + dy * dy > 14.f * 14.f) { const float m = std::sqrt(dx * dx + dy * dy); v = {dx / m, dy / m}; }
                }
            }
        }
        float nx = a.x + v.x * speed * dt, ny = a.y + v.y * speed * dt;
        if (canStand(s, d, nx, ny)) { a.x = nx; a.y = ny; }
        else if (canStand(s, d, nx, a.y)) a.x = nx;
        else if (canStand(s, d, a.x, ny)) a.y = ny;
        else s.animalVel[i] = {};
    }

    // ---- suy nghĩ chậm: săn mồi, trốn chạy, sinh sản, sống chết
    s.tAnimal += dt;
    if (s.tAnimal < kSlow) return;
    const float sdt = s.tAnimal;
    s.tAnimal = 0;

    Grid grid;
    grid.build(an, s.map.w, s.map.h);
    std::vector<uint8_t> dead(an.size(), 0);
    std::vector<Animal> born;
    int perKind[kAnimalKinds] = {0};
    for (const Animal& a : an) perKind[a.kind]++;
    std::vector<int> domesticOf(s.civs.size() + 1, 0);
    for (const Animal& a : an) if (a.civ > 0 && a.civ < domesticOf.size()) domesticOf[a.civ]++;

    for (int i = 0; i < (int)an.size(); i++) {
        Animal& a = an[i];
        if (dead[i]) continue;
        const AnimalDef& d = animalDef(a.kind);
        const int tile = s.tileOf(a.x, a.y);
        s.animalVel[i] = {};

        // môi trường khắc nghiệt
        if (s.map.fire[tile]) a.hp -= 10.f * sdt;
        if (!canStand(s, d, a.x, a.y) && d.habitat != Habitat::Air) a.hp -= 6.f * sdt;   // địa hình bị Chúa đổi
        if (a.hp <= 0 || a.age > d.lifespan) { dead[i] = 1; continue; }
        if (a.hp < d.maxHp) a.hp = std::min(d.maxHp, a.hp + 0.4f * sdt);

        // gia súc hoang trong lãnh thổ -> thuộc vương quốc đó
        if (d.domestic && a.civ == 0 && s.map.tiles[tile].ownerCivId) a.civ = s.map.tiles[tile].ownerCivId;
        if (a.civ > 0) {
            Civ* owner = s.civ(a.civ);
            if (!owner || !owner->alive) a.civ = 0;
            else owner->food += sdt * 0.0025f;
        }

        // săn mồi hoặc bỏ chạy
        float fx = 0, fy = 0, fm = 0;
        int bestPrey = -1; float bestD = 36.f;
        grid.query(a.x, a.y, 6.f, [&](int j) {
            if (j == i || dead[j]) return;
            const Animal& b = an[j];
            const AnimalDef& e = animalDef(b.kind);
            const float dx = b.x - a.x, dy = b.y - a.y, dd = dx * dx + dy * dy;
            if (isPredator(d) && isPrey(d, a.kind, e) && dd < bestD && (a.hp < d.maxHp * 0.95f || hash01(i, (uint32_t)(s.time)) < 0.5f)) {
                bestD = dd; bestPrey = j;
            }
            if (!isPredator(d) && isPredator(e) && isPrey(e, b.kind, d) && dd < 25.f && dd > 1e-4f) {
                const float m = std::sqrt(dd);
                fx -= dx / m; fy -= dy / m; fm = 2.0f;
            }
        });
        if (!isPredator(d) && !d.domestic && d.habitat == Habitat::Land) {     // thú hoang sợ người
            s.sh.query(a.x, a.y, 3.f, [&](int pi) {
                if (pi < 0 || pi >= (int)s.ag.size()) return;
                const float dx = s.ag.x[pi] - a.x, dy = s.ag.y[pi] - a.y, dd = dx * dx + dy * dy;
                if (dd < 6.f && dd > 1e-4f) { const float m = std::sqrt(dd); fx -= dx / m; fy -= dy / m; fm = 1.8f; }
            });
        }
        if (fm > 0 && (fx != 0 || fy != 0)) {
            const float m = std::sqrt(fx * fx + fy * fy);
            s.animalVel[i] = {fx / m * fm, fy / m * fm};
        } else if (bestPrey >= 0) {
            Animal& prey = an[bestPrey];
            const float dx = prey.x - a.x, dy = prey.y - a.y, m = std::max(0.001f, std::sqrt(dx * dx + dy * dy));
            if (m < 1.1f) {
                prey.hp -= 6.f + d.maxHp * 0.45f;
                if (prey.hp <= 0) { dead[bestPrey] = 1; a.hp = std::min(d.maxHp, a.hp + d.maxHp * 0.3f); a.age = std::max(0.f, a.age - 20.f); }
            } else s.animalVel[i] = {dx / m * 1.5f, dy / m * 1.5f};
        }

        // sinh sản
        if (a.age > 30.f && (int)an.size() + (int)born.size() < kMaxAnimals) {
            bool ok = false; float chance = 0.f;
            if (d.domestic) {
                if (a.civ > 0 && a.civ < domesticOf.size()) {
                    const Civ& c = s.civs[a.civ - 1];
                    int cap = 6 + c.bcount[BLD_FARM] * 3 + c.pop / 8;
                    ok = domesticOf[a.civ] < cap && c.food > 10.f; chance = 0.006f;
                }
            } else {
                int near = 0;
                grid.query(a.x, a.y, 7.f, [&](int j) { near += (an[j].kind == a.kind && !dead[j]); });
                ok = near < 8 && perKind[a.kind] < kWildCapPerKind && a.hp > d.maxHp * 0.6f;
                chance = 0.010f;
            }
            if (ok && s.rng.chance(chance * sdt / kSlow)) {
                Animal c;
                c.x = a.x + s.rng.rf(-1.f, 1.f); c.y = a.y + s.rng.rf(-1.f, 1.f);
                c.kind = a.kind; c.civ = a.civ; c.age = 0; c.hp = d.maxHp;
                if (canStand(s, d, c.x, c.y)) { born.push_back(c); perKind[a.kind]++; if (a.civ < domesticOf.size()) domesticOf[a.civ]++; }
            }
        }
    }

    // thợ làm ruộng nuôi gia súc: mỗi vương quốc có trang trại sẽ có vài con
    s.tFarmAnimals += sdt;
    if (s.tFarmAnimals > 12.f) {
        s.tFarmAnimals = 0;
        static const int kFarmKinds[] = {6, 7, 8, 9, 10, 11};
        for (const Civ& c : s.civs) {
            if (!c.alive || c.capital < 0 || c.bcount[BLD_FARM] <= 0 || domesticOf[c.id] >= 2 + c.bcount[BLD_FARM] * 2) continue;
            const int cx = c.capital % s.map.w, cy = c.capital / s.map.w;
            const int kind = kFarmKinds[s.rng.range(0, 6)];
            Animal b;
            b.x = cx + s.rng.rf(-5.f, 5.f); b.y = cy + s.rng.rf(-5.f, 5.f); b.kind = (uint8_t)kind;
            b.civ = c.id; b.age = s.rng.rf(5.f, 40.f); b.hp = animalDef(kind).maxHp;
            if (canStand(s, animalDef(kind), b.x, b.y) && (int)an.size() + (int)born.size() < kMaxAnimals) { born.push_back(b); domesticOf[c.id]++; }
        }
    }

    for (int i = (int)an.size() - 1; i >= 0; i--)
        if (dead[i]) { removeSwap(an, i); }
    s.animalVel.assign(an.size(), Flow{});
    for (const Animal& b : born) an.push_back(b);
    if (s.animalVel.size() != an.size()) s.animalVel.resize(an.size());
}

int butcherNear(Sim& s, float x, float y, float radius) {
    int best = -1; float bd = radius * radius;
    for (int i = 0; i < (int)s.animals.size(); i++) {
        const float dx = s.animals[i].x - x, dy = s.animals[i].y - y, d = dx * dx + dy * dy;
        if (d <= bd) { bd = d; best = i; }
    }
    if (best < 0) return -1;
    const Animal a = s.animals[best];
    if (a.civ > 0) if (Civ* o = s.civ(a.civ)) o->food += 18.f;
    s.fx.push_back({Effect::SPARK, a.x, a.y, 0, 0.8f, 2.f});
    removeSwap(s.animals, best);
    s.animalVel.assign(s.animals.size(), Flow{});
    return a.kind;
}

int herdTo(Sim& s, float x, float y, float radius, int civ) {
    int n = 0;
    for (Animal& a : s.animals) {
        const float dx = a.x - x, dy = a.y - y;
        if (dx * dx + dy * dy > radius * radius || !animalDef(a.kind).domestic) continue;
        a.civ = (uint8_t)civ; n++;
    }
    return n;
}

}  // namespace animalsys
}  // namespace wb
