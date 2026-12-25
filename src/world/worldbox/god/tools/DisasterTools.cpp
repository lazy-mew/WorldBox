// Quyền năng thiên tai / ban phước: Sấm sét, Thiên thạch, Ban phước, Bão tuyết, Bom TNT.
#include "core/AnimalDefs.hpp"
#include "god/ToolUtil.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/FireSystem.hpp"
#include "systems/TerrainGen.hpp"

namespace wb {
namespace {

using godutil::forBrush;

class LightningTool : public IGodTool {
public:
    LightningTool() { info_ = {"lightning", "Sấm sét", "Giáng sét: gây cháy, sát thương cư dân và công trình", ToolGroup::Power, 5, {"tools", 0, 1}}; info_.showPreview = false; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        s.fx.push_back({Effect::LIGHTNING, c.wx, c.wy, 0, 0.5f, 2.f});
        forBrush(s, c.wx, c.wy, 1, [&](int i, float) { firesys::ignite(s, i); });
        for (int i = 0; i < (int)s.ag.size(); i++) {
            const float dx = s.ag.x[i] - c.wx, dy = s.ag.y[i] - c.wy;
            if (dx * dx + dy * dy < 2.5f) s.ag.hp[i] -= 60;
        }
        const int bi = s.map.bldAt[s.tileOf(c.wx, c.wy)];
        if (bi >= 0) s.blds[bi].hp -= 80;
        s.log(4, "Sấm sét giáng xuống (%d, %d)", (int)c.wx, (int)c.wy);
    }
private:
    ToolInfo info_;
};

class MeteorTool : public IGodTool {
public:
    MeteorTool() { info_ = {"meteor", "Thiên thạch", "Mưa thiên thạch rơi xuống vùng cọ", ToolGroup::Power, 6, {"tools", 1, 1}}; info_.usesBrush = true; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        for (int k = 0; k < 6; k++)
            s.meteors.push_back({c.wx + s.rng.rf(-1.f, 1.f) * (4 + c.brush() * 2), c.wy + s.rng.rf(-1.f, 1.f) * (4 + c.brush() * 2), 0.3f + k * 0.5f});
    }
private:
    ToolInfo info_;
};

class BlessTool : public IGodTool {
public:
    BlessTool() { info_ = {"bless", "Ban phước", "Hồi đầy máu và tăng sức mạnh cho cư dân quanh đó", ToolGroup::Power, 7, {"tools", 2, 1}}; info_.showPreview = false; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        s.fx.push_back({Effect::BLESS, c.wx, c.wy, 0, 1.4f, 9.f});
        for (int i = 0; i < (int)s.ag.size(); i++) {
            const float dx = s.ag.x[i] - c.wx, dy = s.ag.y[i] - c.wy;
            if (dx * dx + dy * dy < 81.f) { s.ag.hp[i] = s.cfg.races[s.ag.race[i]].hp; s.ag.buff[i] = 30.f; }
        }
        for (Animal& a : s.animals) {
            const float dx = a.x - c.wx, dy = a.y - c.wy;
            if (dx * dx + dy * dy < 81.f) a.hp = animalDef(a.kind).maxHp;
        }
    }
private:
    ToolInfo info_;
};

class BlizzardTool : public IGodTool {
public:
    BlizzardTool() { info_ = {"blizzard", "Bão tuyết", "Triệu hồi một cơn bão tuyết di chuyển trên bản đồ", ToolGroup::Power, 8, {"tools", 3, 1}}; info_.usesBrush = true; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        s.storms.push_back({c.wx, c.wy, s.rng.rf(-1.5f, 1.5f), s.rng.rf(-1.5f, 1.5f), 6.f + c.brush(), 45.f});
        s.log(4, "Bão tuyết xuất hiện tại (%d, %d)", (int)c.wx, (int)c.wy);
    }
private:
    ToolInfo info_;
};

// Bom TNT: nổ tạo hố, phá công trình và sát thương mọi sinh vật trong bán kính.
class BombTool : public IGodTool {
public:
    BombTool() { info_ = {"bomb", "Bom TNT", "Nổ lớn: tạo hố, phá công trình, giết sinh vật trong bán kính", ToolGroup::Power, 9, {"tools", 5, 1}}; info_.usesBrush = true; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        const int R = 2 + c.brush();
        s.fx.push_back({Effect::EXPLOSION, c.wx, c.wy, 0, 0.9f, (float)R});
        forBrush(s, c.wx, c.wy, R, [&](int i, float d) {
            Tile& t = m.tiles[i];
            t.height = (int8_t)std::clamp((int)t.height - (int)std::lround(4 * (1.0f - d)), -20, 100);
            t.resource = R_NONE; t.resourceHp = 0;
            if (m.bldAt[i] >= 0 && d < 0.85f) buildsys::destroy(s, m.bldAt[i], 0);
            terrain::refreshTile(s, i);
            if (d > 0.6f && s.rng.chance(0.25f)) firesys::ignite(s, i);
        });
        const float r2 = (float)R * R;
        for (int i = 0; i < (int)s.ag.size(); i++) {
            const float dx = s.ag.x[i] - c.wx, dy = s.ag.y[i] - c.wy, d = dx * dx + dy * dy;
            if (d < r2) s.ag.hp[i] -= 160.f * (1.f - d / r2) + 20.f;
        }
        for (int i = (int)s.animals.size() - 1; i >= 0; i--) {
            const float dx = s.animals[i].x - c.wx, dy = s.animals[i].y - c.wy;
            if (dx * dx + dy * dy < r2) { s.animals[i] = s.animals.back(); s.animals.pop_back(); }
        }
        s.animalVel.assign(s.animals.size(), Flow{});
        s.map.ownerDirty = true;
        s.log(4, "Bom TNT phát nổ tại (%d, %d)", (int)c.wx, (int)c.wy);
    }
private:
    ToolInfo info_;
};

WB_REGISTER_TOOL(LightningTool)
WB_REGISTER_TOOL(MeteorTool)
WB_REGISTER_TOOL(BlessTool)
WB_REGISTER_TOOL(BlizzardTool)
WB_REGISTER_TOOL(BombTool)

}  // namespace
}  // namespace wb
