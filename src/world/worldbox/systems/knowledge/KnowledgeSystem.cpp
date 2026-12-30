#include "systems/knowledge/KnowledgeSystem.hpp"

#include <algorithm>
#include <cmath>
#include <istream>
#include <ostream>

#include "systems/Sim.hpp"

namespace wb {
namespace knowledge {

namespace {
constexpr uint32_t kMagic = 0x314B4257;   // "WBK1"
}  // namespace

KnowledgeSystem::KnowledgeSystem(KnowledgeConfig cfg) : cfg_(std::move(cfg)) { reset(); }

void KnowledgeSystem::setConfig(KnowledgeConfig cfg) {
    cfg_ = std::move(cfg);
    for (auto& c : civs_) { c.unlocked.assign(cfg_.unlocks.size(), 0); c.stateCache.assign(cfg_.unlocks.size(), 0); }
}

void KnowledgeSystem::reset() {
    civs_.assign(1, CivState{});
    events_.clear();
    drained_ = produced_ = 0;
    acc_ = shareAcc_ = 0;
    lastTime_ = 0;
}

void KnowledgeSystem::resetCiv(int civ, int race) {
    if (civ <= 0 || civ > 4096) return;
    if (civs_.size() <= (size_t)civ) civs_.resize((size_t)civ + 1);
    initializeCiv(civs_[civ], race);
}

void KnowledgeSystem::initializeCiv(CivState& state, int race) {
    state = CivState{};
    state.init = true;
    state.race = std::clamp(race, 0, kRaces - 1);
    state.level[idx(Domain::Wood)] = 1;
    state.level[idx(Domain::Farming)] = 1;
    state.unlocked.assign(cfg_.unlocks.size(), 0);
    state.stateCache.assign(cfg_.unlocks.size(), 0);
}

float KnowledgeSystem::rate(const char* key) const {
    auto it = cfg_.rates.find(key);
    return it == cfg_.rates.end() ? 0.f : it->second;
}

void KnowledgeSystem::push(KnowledgeEvent e) {
    events_.push_back(std::move(e));
    produced_++;
    while ((int)events_.size() > cfg_.maxEvents) { events_.pop_front(); if (drained_ > 0) drained_--; }
}

std::vector<KnowledgeEvent> KnowledgeSystem::drainEvents() {
    std::vector<KnowledgeEvent> out;
    for (size_t i = drained_; i < events_.size(); i++) out.push_back(events_[i]);
    drained_ = events_.size();
    return out;
}

// ------------------------------------------------------------------------------------ truy vấn
int KnowledgeSystem::level(int civ, Domain d) const { const CivState* s = st(civ); return s ? s->level[idx(d)] : 0; }
float KnowledgeSystem::xp(int civ, Domain d) const { const CivState* s = st(civ); return s ? s->xp[idx(d)] : 0.f; }
int KnowledgeSystem::cap(int civ, Domain d) const { const CivState* s = st(civ); return s ? s->cap[idx(d)] : cfg_.capBase; }

float KnowledgeSystem::xpNeeded(int civ, Domain d) const {
    const CivState* s = st(civ);
    if (!s || s->level[idx(d)] >= kMaxLevel) return 0.f;
    return cfg_.domains[idx(d)].xpToNext[s->level[idx(d)]];
}
float KnowledgeSystem::progress01(int civ, Domain d) const {
    const float need = xpNeeded(civ, d);
    return need <= 0 ? 1.f : std::clamp(xp(civ, d) / need, 0.f, 1.f);
}
float KnowledgeSystem::averageLevel(int civ) const {
    const CivState* s = st(civ);
    if (!s) return 0.f;
    float sum = 0; for (int l : s->level) sum += (float)l;
    return sum / kDomains;
}

bool KnowledgeSystem::unlockedAt(int civ, int i) const {
    const CivState* s = st(civ);
    return s && i >= 0 && i < (int)s->unlocked.size() && s->unlocked[i];
}
bool KnowledgeSystem::unlocked(int civ, const std::string& id) const { return unlockedAt(civ, cfg_.unlockIndex(id)); }
int KnowledgeSystem::state(int civ, int i) const {
    const CivState* s = st(civ);
    return s && i >= 0 && i < (int)s->stateCache.size() ? s->stateCache[i] : 0;
}
int KnowledgeSystem::unlockedCount(int civ) const {
    const CivState* s = st(civ);
    int n = 0; if (s) for (uint8_t u : s->unlocked) n += u;
    return n;
}

bool KnowledgeSystem::allows(int civ, UnlockKind kind, const std::string& key) const {
    bool defined = false;
    for (size_t i = 0; i < cfg_.unlocks.size(); i++) {
        const UnlockDef& u = cfg_.unlocks[i];
        if (u.kind != kind || u.target != key) continue;
        defined = true;
        if (unlockedAt(civ, (int)i)) return true;
    }
    return !defined;
}

float KnowledgeSystem::modifier(int civ, const std::string& key) const {
    float sum = 0;
    for (size_t i = 0; i < cfg_.unlocks.size(); i++) {
        if (!unlockedAt(civ, (int)i)) continue;
        auto it = cfg_.unlocks[i].modifiers.find(key);
        if (it != cfg_.unlocks[i].modifiers.end()) sum += it->second;
    }
    return sum;
}

std::vector<Missing> KnowledgeSystem::missing(int civ, const std::string& id) const {
    std::vector<Missing> out;
    const UnlockDef* u = cfg_.findUnlock(id);
    const CivState* s = st(civ);
    if (!u || !s) return out;
    for (const Requirement& r : u->requires)
        if (s->level[idx(r.domain)] < r.level) out.push_back({cfg_.domains[idx(r.domain)].name, s->level[idx(r.domain)], r.level});
    for (const std::string& a : u->requiresUnlocks)
        if (!unlocked(civ, a)) { const UnlockDef* au = cfg_.findUnlock(a); out.push_back({au ? au->name : a, 0, 1}); }
    if (s->pop < u->minPop) out.push_back({"Dân", s->pop, u->minPop});
    if (s->intel < u->minIntel) out.push_back({"Trí tuệ", (int)std::lround(s->intel * 100), (int)std::lround(u->minIntel * 100)});
    return out;
}

// ------------------------------------------------------------------------------------ nguồn học
void KnowledgeSystem::addXp(int civ, CivState& cs, int d, float amount, int year, const std::string& why) {
    if (amount <= 0 || !cs.init) return;
    const DomainDef& dd = cfg_.domains[d];
    cs.xp[d] += amount;
    while (cs.level[d] < kMaxLevel && cs.level[d] < cs.cap[d] && cs.xp[d] >= dd.xpToNext[cs.level[d]]) {
        cs.xp[d] -= dd.xpToNext[cs.level[d]];
        cs.level[d]++;
        KnowledgeEvent e;
        e.type = KnowledgeEvent::LevelUp; e.year = year; e.civ = civ; e.domain = (Domain)d; e.level = cs.level[d];
        e.text = dd.name + " đạt bậc " + std::to_string(cs.level[d]) + (why.empty() ? "" : " (" + why + ")");
        push(std::move(e));
    }
    // kẹt ở trần: kinh nghiệm dồn lại nhưng không vượt ngưỡng bậc kế
    if (cs.level[d] >= kMaxLevel) cs.xp[d] = 0;
    else if (cs.level[d] >= cs.cap[d]) cs.xp[d] = std::min(cs.xp[d], dd.xpToNext[cs.level[d]] * 0.99f);
}

void KnowledgeSystem::learn(int civ, Domain d, float amount, const std::string& why) {
    CivState* cs = st(civ);
    if (!cs || !cs->init) return;
    addXp(civ, *cs, idx(d), amount * cfg_.domains[idx(d)].raceAffinity[std::clamp(cs->race, 0, kRaces - 1)], 0, why);
}

void KnowledgeSystem::inherit(int child, int parent, float fraction) {
    if (child <= 0 || child > 4096 || parent <= 0 || parent >= (int)civs_.size()) return;
    CivState* c = nullptr;
    if (civs_.size() <= (size_t)child) civs_.resize((size_t)child + 1);
    c = &civs_[child];
    const CivState* p = st(parent);
    if (!p || !p->init) return;
    fraction = std::clamp(fraction, 0.f, 1.f);
    if (!c->init) {
        initializeCiv(*c, p->race);
        c->peakPop = (int)std::floor(p->peakPop * fraction);
    }
    for (int d = 0; d < kDomains; d++) {
        c->level[d] = std::max(c->level[d], (int)std::floor(p->level[d] * fraction));
        c->xp[d] = p->xp[d] * fraction;
    }
    KnowledgeEvent e; e.type = KnowledgeEvent::Inherited; e.civ = child;
    e.text = "Thừa hưởng kiến thức từ nước mẹ";
    push(std::move(e));
}

void KnowledgeSystem::transfer(int from, int to, float fraction) {
    const CivState* f = st(from); CivState* t = st(to);
    if (!f || !t || !t->init) return;
    fraction = std::clamp(fraction, 0.f, 1.f);
    for (int d = 0; d < kDomains; d++) {
        if (f->level[d] <= t->level[d]) continue;
        const float need = cfg_.domains[d].xpToNext[std::min(t->level[d], kMaxLevel - 1)];
        addXp(to, *t, d, need * fraction * (float)(f->level[d] - t->level[d]), 0, "học từ nước bị chiếm");
    }
}

// Học bằng làm: đo từ trạng thái thế giới (không cần hook vào các hệ thống khác).
void KnowledgeSystem::gather(const Sim& s, const Civ& c, CivState& cs, float dt, std::array<float, kDomains>& g) {
    auto cnt = [&](const char* key) {
        for (int i = 1; i < BLD_COUNT; i++) if (s.cfg.blds[i].key == key) return (float)c.bcount[i];
        return 0.f;
    };
    auto dStock = [&](int r) { return std::max(0.f, c.stock[r] - cs.lastStock[r]); };
    const float pop = (float)c.pop;
    g[idx(Domain::Wood)]  = rate("wood_stock") * dStock(R_WOOD) + rate("wood_build") * (cnt("house") + cnt("workshop") + cnt("storage")) * dt + rate("wood_pop") * pop * dt;
    g[idx(Domain::Stone)] = rate("stone_stock") * (dStock(R_STONE) + 0.5f * dStock(R_GOLD)) + rate("stone_build") * (cnt("storage") + cnt("watchtower") + cnt("castle")) * dt + rate("stone_pop") * pop * dt;
    g[idx(Domain::Metal)] = rate("metal_stock") * (dStock(R_IRON) + dStock(R_GOLD) + dStock(R_DIAMOND) + dStock(R_TITANIUM)) + rate("metal_build") * (cnt("workshop") + 2.f * cnt("foundry")) * dt + rate("metal_craft") * c.craftRate * dt;
    g[idx(Domain::Farming)] = rate("farm_food") * std::max(0.f, c.foodRate) * dt + rate("farm_build") * (cnt("farm") + cnt("terrace")) * dt + rate("farm_pop") * pop * dt;
    int seaCaravans = 0;
    for (const Caravan& cv : s.caravans) if (cv.sea && (cv.from == c.id || cv.to == c.id)) seaCaravans++;
    int anyCaravans = 0;
    for (const Caravan& cv : s.caravans) if (cv.from == c.id || cv.to == c.id) anyCaravans++;
    float shipTraining = 0;
    for (int i = 1; i < BLD_COUNT; ++i)
        shipTraining += s.cfg.blds[i].navalTraining * c.bcount[i];
    int warships = 0;
    for (const NavalShip& ship : s.fleet) warships += ship.civ == c.id;
    g[idx(Domain::Maritime)] = rate("sea_harbor") * cnt("harbor") * dt +
        rate("sea_caravan") * (float)seaCaravans * dt +
        rate("sea_training") * shipTraining * dt + rate("sea_fleet") * (float)warships * dt;
    g[idx(Domain::Military)] = rate("mil_soldiers") * (float)c.soldiers * dt + (c.atWar ? rate("mil_war") * dt * std::min(5.f, 1.f + c.soldiers * 0.1f) : 0.f)
                               + rate("mil_casualty") * (float)std::max(0, c.casualties - cs.lastCasualties)
                               + rate("mil_build") * (cnt("garrison") + cnt("barracks") + cnt("castle") +
                                   cnt("archery_range") + cnt("stable") + cnt("naval_academy")) * dt;
    g[idx(Domain::Trade)] = rate("trade_rate") * c.tradeRate * dt + rate("trade_market") * (cnt("market") + 2.f * cnt("grandmarket")) * dt + rate("trade_caravan") * (float)anyCaravans * dt;
    g[idx(Domain::Scholar)] = rate("scholar_research") * c.buildResearch * dt + rate("scholar_scholars") * (float)c.scholars * dt + rate("scholar_pop") * pop * dt;
    for (int r = 0; r < R_COUNT; r++) cs.lastStock[r] = c.stock[r];
    cs.lastCasualties = c.casualties;
}

void KnowledgeSystem::computeCaps(const Sim& s, const Civ& c, CivState& cs) {
    auto has = [&](const std::string& key) {
        for (int i = 1; i < BLD_COUNT; i++) if (s.cfg.blds[i].key == key) return c.bcount[i] > 0;
        return false;
    };
    int g = cfg_.capBase;
    for (const std::string& k : cfg_.capBuildings) if (!k.empty() && has(k)) g++;
    g += (c.pop >= 25) + (c.pop >= 80) + (c.pop >= 200);   // dân đông tự tích lũy được tri thức, tránh bế tắc
    cs.globalCap = std::min(kMaxLevel, g);
    for (int d = 0; d < kDomains; d++) {
        const DomainDef& dd = cfg_.domains[d];
        bool practiced = dd.practiceBuildings.empty();
        for (const std::string& k : dd.practiceBuildings) practiced = practiced || has(k);
        cs.cap[d] = std::min(cs.globalCap, practiced ? kMaxLevel : cfg_.practiceFreeLevel);
    }
}

void KnowledgeSystem::applyDecay(CivState& cs, int civ, float dt, int year) {
    const bool crashed = cs.peakPop >= 20 && cs.pop < cs.peakPop * 0.5f;
    for (int d = 0; d < kDomains; d++) {
        const DomainDef& dd = cfg_.domains[d];
        float lose = 0;
        if (cs.level[d] > cs.cap[d]) lose += cfg_.decayRate * dd.xpToNext[std::max(0, cs.level[d] - 1)] * dt;
        if (crashed && cs.level[d] > 0) lose += cfg_.crashDecay * dd.xpToNext[std::max(0, cs.level[d] - 1)] * dt;
        if (lose <= 0) continue;
        cs.xp[d] -= lose;
        if (cs.xp[d] < 0 && cs.level[d] > 0) {
            cs.level[d]--;
            cs.xp[d] = dd.xpToNext[cs.level[d]] * 0.9f;
            KnowledgeEvent e;
            e.type = KnowledgeEvent::LevelDown; e.year = year; e.civ = civ; e.domain = (Domain)d; e.level = cs.level[d];
            e.text = dd.name + " tụt xuống bậc " + std::to_string(cs.level[d]) + (crashed ? " (dân số sụt mạnh)" : " (mất công trình thực hành)");
            push(std::move(e));
        } else if (cs.xp[d] < 0) cs.xp[d] = 0;
    }
}

void KnowledgeSystem::evalUnlocks(CivState& cs, int civ, int year, bool announce) {
    const size_t n = cfg_.unlocks.size();
    cs.unlocked.resize(n, 0);
    cs.stateCache.resize(n, 0);
    std::vector<uint8_t> now(n, 0), near(n, 0);
    // lặp nhiều lượt vì mục phụ thuộc mục khác (đồ thị không chu trình, tối đa n lượt)
    for (size_t pass = 0; pass < n; pass++) {
        bool changed = false;
        for (size_t i = 0; i < n; i++) {
            if (now[i]) continue;
            const UnlockDef& u = cfg_.unlocks[i];
            int shortBy = 0; bool hardFail = false;
            for (const Requirement& r : u.requires) {
                const int have = cs.level[idx(r.domain)];
                if (have < r.level) { shortBy += r.level - have; if (r.level - have > 1) hardFail = true; }
            }
            for (const std::string& a : u.requiresUnlocks) {
                const int j = cfg_.unlockIndex(a);
                if (j < 0 || !now[j]) { shortBy++; if (j < 0 || !near[j]) hardFail = true; }
            }
            if (cs.pop < u.minPop) { shortBy++; if (cs.pop < u.minPop * 0.6f) hardFail = true; }
            if (cs.intel < u.minIntel) { shortBy++; if (cs.intel < u.minIntel - 0.15f) hardFail = true; }
            if (shortBy == 0) { now[i] = 1; changed = true; }
            else near[i] = (shortBy <= 1 && !hardFail) ? 1 : 0;
        }
        if (!changed) break;
    }
    for (size_t i = 0; i < n; i++) {
        if (announce && now[i] != cs.unlocked[i]) {
            const UnlockDef& u = cfg_.unlocks[i];
            KnowledgeEvent e;
            e.type = now[i] ? KnowledgeEvent::Unlocked : KnowledgeEvent::Lost; e.year = year; e.civ = civ;
            e.domain = u.lane(); e.level = u.column();
            e.text = (now[i] ? "Mở khoá: " : "Mất khả năng: ") + u.name;
            push(std::move(e));
        }
        cs.unlocked[i] = now[i];
        cs.stateCache[i] = now[i] ? 2 : (near[i] ? 1 : 0);
    }
}

// Giao lưu: kiến thức lan từ nước giỏi sang nước kém hơn nếu quan hệ tốt và không đánh nhau.
void KnowledgeSystem::share(const Sim& s, float dt) {
    for (const Civ& a : s.civs) {
        if (!a.alive) continue;
        CivState* ca = st(a.id);
        if (!ca || !ca->init) continue;
        for (const Civ& b : s.civs) {
            if (!b.alive || a.id == b.id || s.war[a.id][b.id] || s.rel[a.id][b.id] < 40) continue;
            const CivState* cb = st(b.id);
            if (!cb || !cb->init) continue;
            const float closeness = std::clamp((s.rel[a.id][b.id] - 40) / 60.f, 0.f, 1.f);
            for (int d = 0; d < kDomains; d++) {
                const int diff = cb->level[d] - ca->level[d];
                if (diff <= 0) continue;
                const float need = cfg_.domains[d].xpToNext[std::min(ca->level[d], kMaxLevel - 1)];
                addXp(a.id, *ca, d, need * cfg_.shareStrength * closeness * (float)diff * dt / std::max(1.f, cfg_.shareInterval), s.year(), "giao lưu với " + s.civName(b.id));
            }
        }
    }
}

void KnowledgeSystem::step(const Sim& s, float dt) {
    if (civs_.size() < s.civs.size() + 1) civs_.resize(s.civs.size() + 1);
    const int year = s.year();
    for (const Civ& c : s.civs) {
        CivState& cs = civs_[c.id];
        if (!c.alive) { cs.init = false; continue; }
        if (!cs.init) {
            initializeCiv(cs, c.race);
        }
        if (!cs.synced) {
            for (int r = 0; r < R_COUNT; r++) cs.lastStock[r] = c.stock[r];
            cs.lastCasualties = c.casualties;
        }
        cs.race = std::clamp<int>(c.race, 0, kRaces - 1);
        cs.pop = c.pop; cs.peakPop = std::max(cs.peakPop, c.pop); cs.intel = c.intel;
        computeCaps(s, c, cs);

        std::array<float, kDomains> gain{};
        gather(s, c, cs, dt, gain);
        const float intelMul = 0.75f + 0.5f * c.intel;
        const float scholarMul = 1.f + 0.15f * c.buildResearch;     // viện nghiên cứu đẩy nhanh mọi lĩnh vực
        for (int d = 0; d < kDomains; d++) {
            const float aff = cfg_.domains[d].raceAffinity[cs.race];
            addXp(c.id, cs, d, gain[d] * aff * intelMul * (d == idx(Domain::Scholar) ? 1.f : scholarMul), year);
        }
        applyDecay(cs, c.id, dt, year);
        evalUnlocks(cs, c.id, year, cs.synced);
        cs.synced = true;
    }
    shareAcc_ += dt;
    if (shareAcc_ >= cfg_.shareInterval) { share(s, shareAcc_); shareAcc_ = 0; }
}

void KnowledgeSystem::update(const Sim& s, float dt) {
    if (s.time + 1.0 < lastTime_) reset();        // thế giới mới hoặc đã mở bản lưu cũ
    lastTime_ = s.time;
    acc_ += dt;
    if (acc_ < 1.0f) return;
    const float elapsed = acc_;
    acc_ = 0;
    step(s, elapsed);
}

void KnowledgeSystem::rebuildDerivedState(const Sim& s) {
    if (civs_.size() < s.civs.size() + 1) civs_.resize(s.civs.size() + 1);
    for (const Civ& c : s.civs) {
        CivState& cs = civs_[c.id];
        if (!c.alive) {
            cs.init = false;
            continue;
        }
        if (!cs.init) initializeCiv(cs, c.race);
        cs.race = std::clamp<int>(c.race, 0, kRaces - 1);
        cs.pop = c.pop;
        cs.peakPop = std::max(cs.peakPop, c.pop);
        cs.intel = c.intel;
        computeCaps(s, c, cs);
        for (int r = 0; r < R_COUNT; r++) cs.lastStock[r] = c.stock[r];
        cs.lastCasualties = c.casualties;
        cs.synced = true;
        evalUnlocks(cs, c.id, s.year(), false);
    }
    acc_ = shareAcc_ = 0;
    lastTime_ = s.time;
}

// ------------------------------------------------------------------------------------ lưu / tải
namespace {
template <class T> void wr(std::ostream& o, const T& v) { o.write(reinterpret_cast<const char*>(&v), sizeof(T)); }
template <class T> bool rd(std::istream& i, T& v) { i.read(reinterpret_cast<char*>(&v), sizeof(T)); return (bool)i; }
}

bool KnowledgeSystem::write(std::ostream& o) const {
    wr(o, kMagic);
    const uint32_t n = (uint32_t)civs_.size();
    wr(o, n);
    for (const CivState& c : civs_) {
        wr(o, (uint8_t)c.init);
        for (int d = 0; d < kDomains; d++) { wr(o, (int32_t)c.level[d]); wr(o, c.xp[d]); }
        wr(o, (int32_t)c.peakPop);
    }
    return (bool)o;
}

bool KnowledgeSystem::read(std::istream& in) {
    uint32_t magic = 0, n = 0;
    if (!rd(in, magic) || magic != kMagic || !rd(in, n) || n > 4096) return false;
    std::vector<CivState> tmp(n);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t init = 0; int32_t pk = 0;
        if (!rd(in, init)) return false;
        tmp[i].init = init != 0;
        for (int d = 0; d < kDomains; d++) {
            int32_t lv = 0;
            if (!rd(in, lv) || !rd(in, tmp[i].xp[d])) return false;
            tmp[i].level[d] = std::clamp<int>(lv, 0, kMaxLevel);
        }
        if (!rd(in, pk)) return false;
        tmp[i].peakPop = pk;
        tmp[i].unlocked.assign(cfg_.unlocks.size(), 0);
        tmp[i].stateCache.assign(cfg_.unlocks.size(), 0);
        for (int d = 0; d < kDomains; d++) tmp[i].cap[d] = kMaxLevel;
    }
    civs_ = std::move(tmp);
    events_.clear(); drained_ = produced_ = 0; acc_ = shareAcc_ = 0; lastTime_ = 0;
    return true;
}

}  // namespace knowledge
}  // namespace wb
