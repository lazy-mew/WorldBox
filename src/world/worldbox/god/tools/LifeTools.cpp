// Công cụ sinh vật: thả tộc, thả động vật, giết thịt, chăn thả, đặt điểm spawn Agent-RL, tạo Agent ngẫu nhiên.
#include "god/ToolUtil.hpp"
#include "systems/AgentAI.hpp"
#include "systems/AnimalSystem.hpp"

namespace wb {
namespace {

class SpawnRaceTool : public IGodTool {
public:
    SpawnRaceTool() {
        info_ = {"spawn_race", "Thả sinh vật", "Thả một nhóm cư dân của tộc đã chọn", ToolGroup::Creature, 0};
        for (int r = 0; r < RACE_COUNT; r++) {
            static const char* names[RACE_COUNT] = {"Người", "Yêu tinh", "Orc", "Người lùn"};
            info_.variants.push_back({names[r], {"human", 3, r}});   // hàng = tộc, cột 3 = chiến binh
        }
        info_.showPreview = false;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim; WorldMap& m = s.map;
        const int t = s.tileOf(c.wx, c.wy);
        if (m.tiles[t].height < -5) return;
        const int owner = m.tiles[t].ownerCivId;
        const int race = std::clamp(c.variant(), 0, (int)RACE_COUNT - 1);
        for (int k = 0; k < 5; k++) {
            const float x = c.wx + s.rng.rf(-1.5f, 1.5f), y = c.wy + s.rng.rf(-1.5f, 1.5f);
            if (!s.inMap(x, y) || m.tiles[s.tileOf(x, y)].height < -5) continue;
            agentsys::spawn(s, race, x, y, owner, s.rng.rf(16, 30));
        }
    }
private:
    ToolInfo info_;
};

class AgentTargetTool : public IGodTool {   // chọn đích cho nhiệm vụ, bấm trước khi đặt agent
public:
    AgentTargetTool() { info_ = {"agent_target", "Đặt đích nhiệm vụ", "Chọn nơi agent sẽ tới (thám hiểm, lập quốc)", ToolGroup::Creature, 90}; info_.showPreview = false; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click || !c.sim.inMap(c.wx, c.wy)) return;
        if (c.services.setMissionTarget) c.services.setMissionTarget(c.sim.tileOf(c.wx, c.wy));
    }
private:
    ToolInfo info_;
};
WB_REGISTER_TOOL(AgentTargetTool)

class ButcherTool : public IGodTool {
public:
    ButcherTool() { info_ = {"butcher", "Giết thịt", "Giết con vật gần nhất; gia súc có chủ cho lương thực", ToolGroup::Event, 3}; info_.showPreview = false; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        const int kind = animalsys::butcherNear(c.sim, c.wx, c.wy, 1.6f);
        if (kind >= 0) c.sim.log(0, "%s bị giết thịt tại (%d, %d)", animalDef(kind).name, (int)c.wx, (int)c.wy);
    }
private:
    ToolInfo info_;
};

class HerdTool : public IGodTool {
public:
    HerdTool() { info_ = {"herd", "Chăn thả", "Giao gia súc trong vùng cọ cho vương quốc sở tại", ToolGroup::Event, 4}; info_.usesBrush = true; }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        const int owner = godutil::civAt(c.sim, c.wx, c.wy);
        if (!owner) { c.services.say("Hãy chăn thả trong lãnh thổ một vương quốc"); return; }
        const int n = animalsys::herdTo(c.sim, c.wx, c.wy, (float)c.brush(), owner);
        if (n) c.sim.log(0, "%s chăn thả %d gia súc", c.sim.civName(owner).c_str(), n);
        else c.services.say("Không có gia súc trong vùng cọ");
    }
private:
    ToolInfo info_;
};

// 24 loài động vật: mỗi loài một ô (icon cắt từ animals.png).
class SpawnAnimalTool : public IGodTool {
public:
    SpawnAnimalTool() {
        info_ = {"spawn_animal", "Thả động vật", "Thả 3 con của loài đã chọn", ToolGroup::Animal, 0};
        for (int k = 0; k < kAnimalKinds; k++) info_.variants.push_back({animalDef(k).name, {"animals", animalDef(k).sprite % 6, animalDef(k).sprite / 6}});
        info_.showPreview = false;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        Sim& s = c.sim;
        const int kind = std::clamp(c.variant(), 0, kAnimalKinds - 1);
        int placed = 0;
        for (int k = 0; k < 6 && placed < 3; k++) {
            const float x = c.wx + s.rng.rf(-1.5f, 1.5f), y = c.wy + s.rng.rf(-1.5f, 1.5f);
            const int tile = s.inMap(x, y) ? s.tileOf(x, y) : 0;
            const int owner = animalDef(kind).domestic ? s.map.tiles[tile].ownerCivId : 0;
            if (animalsys::spawn(s, kind, x, y, owner, s.rng.rf(1.f, 20.f)) >= 0) placed++;
        }
        if (!placed) c.services.say(std::string(animalDef(kind).name) + " không sống được ở đây");
    }
private:
    ToolInfo info_;
};

// Đặt điểm spawn cho Agent-RL: chọn tộc theo biến thể, tên lấy từ ô nhập tên.
class PlaceAgentTool : public IGodTool {
public:
    PlaceAgentTool() {
        info_ = {"place_agent", "Đặt Agent", "Bấm lên bất kỳ đâu để đặt agent với nhiệm vụ đã chọn ở bảng Agent", ToolGroup::Creature, 1};
        static const char* names[RACE_COUNT] = {"Agent Người", "Agent Yêu tinh", "Agent Orc", "Agent Người lùn"};
        for (int r = 0; r < RACE_COUNT; r++) info_.variants.push_back({names[r], {}});
        info_.showPreview = true;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        if (!c.click) return;
        std::string err;
        const int race = std::clamp(c.variant(), 0, (int)RACE_COUNT - 1);
        if (c.services.spawnAgent && c.services.spawnAgent(race, c.wx, c.wy, c.state.agentName, err))
            c.services.say(std::string("Đã đặt agent \"") + c.state.agentName + "\" tại (" + std::to_string((int)c.wx) + ", " + std::to_string((int)c.wy) + ")");
        else c.services.say("Không đặt được agent: " + err);
    }
private:
    ToolInfo info_;
};

class RandomAgentTool : public IGodTool {
public:
    RandomAgentTool() {
        info_ = {"random_agent", "Agent ngẫu nhiên", "Tạo Agent-RL tại ô trống trong lãnh thổ của tộc đang chọn", ToolGroup::Creature, 2};
        info_.instant = true; info_.showPreview = false;
    }
    const ToolInfo& info() const override { return info_; }
    void use(ToolContext& c) override {
        std::string err;
        const int race = std::clamp(c.state.race, 0, (int)RACE_COUNT - 1);
        if (c.services.spawnRandomAgent && c.services.spawnRandomAgent(race, err)) c.services.say("Đã thêm Agent-RL; bắt đầu khám phá");
        else c.services.say("Không tạo được agent: " + err);
    }
private:
    ToolInfo info_;
};

WB_REGISTER_TOOL(SpawnRaceTool)
WB_REGISTER_TOOL(ButcherTool)
WB_REGISTER_TOOL(HerdTool)
WB_REGISTER_TOOL(SpawnAnimalTool)
WB_REGISTER_TOOL(PlaceAgentTool)
WB_REGISTER_TOOL(RandomAgentTool)

}  // namespace
}  // namespace wb
