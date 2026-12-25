// Quyền năng kích động ngoại giao: Xung đột 2 nước, Liên minh 2 nước, Ly khai một ngôi làng/thành phố.
#include "god/ToolUtil.hpp"
#include "systems/BuildSystem.hpp"
#include "systems/CivSystem.hpp"

namespace wb {
namespace {

// Lớp cơ sở cho quyền năng "rải lên hai vương quốc": bấm nước A rồi bấm nước B.
class PairTool : public IGodTool {
public:
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        const int civId = godutil::civAt(c.sim, c.wx, c.wy);
        if (!civId) { c.services.say("Hãy rải lên một vương quốc (lãnh thổ hoặc làng của họ)"); return; }
        if (!first_) {
            first_ = civId;
            c.sim.fx.push_back({Effect::BLESS, c.wx, c.wy, 0, 1.0f, 4.f});
            c.sim.log(3, "Đã chọn %s làm nước thứ nhất; hãy rải tiếp lên nước thứ hai", c.sim.civName(civId).c_str());
            c.services.say("Đã chọn " + c.sim.civName(civId) + " — rải tiếp lên nước thứ hai");
            return;
        }
        if (first_ == civId) { c.services.say("Hãy chọn một vương quốc khác"); return; }
        const int a = first_;
        first_ = 0;
        if (!c.sim.civ(a) || !c.sim.civ(a)->alive) { c.services.say("Nước thứ nhất đã diệt vong"); return; }
        c.sim.fx.push_back({Effect::BLESS, c.wx, c.wy, 0, 1.0f, 4.f});
        apply(c.sim, a, civId);
    }
    void onDeselected(Sim&) override { first_ = 0; }
    std::string status() const override { return first_ ? "Đã chọn nước thứ nhất — hãy rải lên nước thứ hai" : "Rải lên nước thứ nhất"; }
    int first() const { return first_; }

protected:
    virtual void apply(Sim& s, int a, int b) = 0;
    ToolInfo info_;
private:
    int first_ = 0;
};

class ConflictTool : public PairTool {
public:
    ConflictTool() {
        info_ = {"conflict", "Xung đột", "Rải lên nước A rồi nước B: hai nước lao vào chiến tranh", ToolGroup::Event, 0};
        info_.showPreview = false;
    }
protected:
    void apply(Sim& s, int a, int b) override {
        s.pactBias[a][b] = s.pactBias[b][a] = -70;
        if (!s.war[a][b]) civsys::declareWar(s, a, b);
        s.log(1, "%s và %s bị kích động rơi vào xung đột", s.civName(a).c_str(), s.civName(b).c_str());
    }
};

class AllianceTool : public PairTool {
public:
    AllianceTool() {
        info_ = {"alliance", "Liên minh", "Rải lên nước A rồi nước B: hai nước chấm dứt chiến tranh và kết minh", ToolGroup::Event, 1};
        info_.showPreview = false;
    }
protected:
    void apply(Sim& s, int a, int b) override {
        s.pactBias[a][b] = s.pactBias[b][a] = 80;
        s.war[a][b] = s.war[b][a] = 0;
        s.rel[a][b] = s.rel[b][a] = 100;
        s.metTrade[a][b] = s.metTrade[b][a] = 1;
        s.log(3, "%s và %s được kích động kết minh", s.civName(a).c_str(), s.civName(b).c_str());
    }
};

// Một ngôi làng / thành phố của một vương quốc bị kích động ly khai, lập vương quốc mới.
class SecessionTool : public IGodTool {
public:
    SecessionTool() {
        info_ = {"secession", "Ly khai", "Rải lên một làng/thành phố: nơi đó ly khai khỏi vương quốc mẹ", ToolGroup::Event, 2};
        info_.showPreview = false;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        const int civId = godutil::civAt(s, c.wx, c.wy);
        if (!civId) { c.services.say("Hãy rải lên một làng hoặc thành phố của vương quốc nào đó"); return; }
        // ngôi làng gần con trỏ nhất của vương quốc đó (nhà ở / thủ đô)
        int center = -1; float bd = 1e9f;
        for (const Building& b : s.blds) {
            if (!b.alive || b.civ != civId || !b.done) continue;
            if (b.type != BLD_HOUSE && b.type != BLD_TOWNHALL) continue;
            const float dx = (b.tile % s.map.w + 0.5f) - c.wx, dy = (b.tile / s.map.w + 0.5f) - c.wy;
            if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; center = b.tile; }
        }
        if (center < 0) { c.services.say("Nơi này chưa có làng để ly khai"); return; }
        const std::string parent = s.civName(civId);
        const int id = civsys::secede(s, civId, center, 15.f, true);
        if (!id) { c.services.say("Không có cư dân nào ở đó để ly khai"); return; }
        s.fx.push_back({Effect::BLESS, (float)(center % s.map.w), (float)(center / s.map.w), 0, 1.2f, 6.f});
        c.services.say(s.civName(id) + " ly khai khỏi " + parent);
    }
private:
    ToolInfo info_;
};

WB_REGISTER_TOOL(ConflictTool)
WB_REGISTER_TOOL(AllianceTool)
WB_REGISTER_TOOL(SecessionTool)

}  // namespace
}  // namespace wb
