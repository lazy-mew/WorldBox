// WorldBox C++ — God game mô phỏng thế giới (SFML 2.6 + Dear ImGui)
#include <SFML/Graphics.hpp>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <exception>

#include "core/CameraCtrl.hpp"
#include "systems/AgentIntegration.hpp"
#include "systems/MissionSystem.hpp"
#include "god/GodTool.hpp"
#include "systems/RenderSys.hpp"
#include "systems/SaveLoad.hpp"
#include "systems/WorldSnapshots.hpp"
#include "systems/Sim.hpp"
#include "ui/HudManager.hpp"

namespace fs = std::filesystem;
using namespace wb;

static fs::path findAssets(const char* argv0) {
    fs::path exe = fs::absolute(argv0).parent_path();
    const fs::path cands[] = {exe / "assets", fs::current_path() / "assets", exe / ".." / "assets", exe / ".." / ".." / "assets"};
    for (const auto& c : cands)
        if (fs::exists(c / "fonts")) return fs::weakly_canonical(c);
    return exe / "assets";
}

int main(int argc, char** argv) {
    uint64_t seed = (uint64_t)std::chrono::system_clock::now().time_since_epoch().count() % 100000;
    int size = 256, shotYears = -1;
    float zoomArg = 0;
    std::string showPanels, startTool; int startVariant = 0; bool showCurrents = false, testAgent = false;
    std::string shotPath;


    for (int i = 1; i < argc; i++) {
        if (!std::strcmp(argv[i], "--seed") && i + 1 < argc) seed = std::strtoull(argv[++i], nullptr, 10);
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) size = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--shot") && i + 1 < argc) shotPath = argv[++i];        // chụp màn hình rồi thoát (để kiểm thử)
        else if (!std::strcmp(argv[i], "--zoom") && i + 1 < argc) zoomArg = (float)std::atof(argv[++i]);      // zoom vào vương quốc đông dân nhất
        else if (!std::strcmp(argv[i], "--panels") && i + 1 < argc) showPanels = argv[++i];      // mở sẵn các bảng (vd. races,agents) để chụp thử
        else if (!std::strcmp(argv[i], "--tool") && i + 1 < argc) startTool = argv[++i];
        else if (!std::strcmp(argv[i], "--variant") && i + 1 < argc) startVariant = std::atoi(argv[++i]);
        else if (!std::strcmp(argv[i], "--currents")) showCurrents = true;
        else if (!std::strcmp(argv[i], "--agent")) testAgent = true;      // tạo sẵn 1 agent-RL (để chụp thử bảng Agent)
        else if (!std::strcmp(argv[i], "--years") && i + 1 < argc) shotYears = std::atoi(argv[++i]);
    }

    const bool showStartScreen = shotPath.empty() && shotYears < 0 && zoomArg <= 0 &&
                                 showPanels.empty() && startTool.empty() && !testAgent && !showCurrents;

    const fs::path assets = findAssets(argv[0]);
    const fs::path saveDir = assets.parent_path() / "saves";
    std::error_code ec;
    fs::create_directories(saveDir, ec);

    auto sim = std::make_unique<Sim>();
    sim->cfg.loadFile((assets / "config" / "game.json").string());

    knowledge::KnowledgeConfig knowledgeConfig = knowledge::KnowledgeConfig::defaults();
    std::string knowledgeError;

    if (!knowledgeConfig.loadFile((assets / "knowledge.json").string(), &knowledgeError))
        std::fprintf(stderr, "Không nạp được assets/knowledge.json (%s); dùng cấu hình tri thức mặc định.\n", knowledgeError.c_str());
    sim->knowledge.setConfig(std::move(knowledgeConfig));
    sim->newWorld(seed, size = std::clamp(size, 64, 1024), !showStartScreen);
    AgentIntegration agentIntegration(assets.parent_path() / "agent_experience");
    const float simDt = 1.0f / sim->cfg.ticksPerSecond;
    if (shotYears > 0) while (sim->year() < shotYears) sim->step(simDt);

    const std::string windowTitle = "WorldBox C++ — Mô phỏng thế giới";
    sf::RenderWindow window(
        sf::VideoMode(1366, 768),
        sf::String::fromUtf8(windowTitle.begin(), windowTitle.end()));
    window.setFramerateLimit(60);

    HudManager hud;
    if (!hud.init(window, (assets / "fonts" / "DejaVuSans.ttf").string(), (assets / "sources").string())) { std::fprintf(stderr, "Không khởi tạo được ImGui/font\n"); return 1; }

    RenderSys rs;
    rs.loadAssets(assets.string());
    rs.init(*sim);

    CameraCtrl cam;
    cam.init(sim->map.w, sim->map.h, window.getSize());

    if (zoomArg > 0) {
        const Civ* best = nullptr;
        for (const Civ& c : sim->civs) if (c.alive && c.capital >= 0 && (!best || c.pop > best->pop)) best = &c;
        if (best) { cam.center = {(float)(best->capital % sim->map.w), (float)(best->capital / sim->map.w)}; cam.tilePx = zoomArg; }
    }

    if (testAgent) {
        try {
            agentIntegration.spawnExplorer(*sim, 1);
            for (int i = 0; i < 80; i++) { agentIntegration.update(*sim); sim->step(simDt); }
        } catch (const std::exception& e) { std::fprintf(stderr, "Không tạo được agent thử: %s\n", e.what()); }
    }
    ToolState tool;
    HudState st;
    WorldSnapshots snaps;

    st.seedInput = (int)seed; st.newSize = size;
    st.showStartScreen = showStartScreen;
    st.paused = showStartScreen;
    sf::Clock clock, animClock;
    double accum = 0, fpsAcc = 0; int fpsN = 0;
    int shotFrames = 0;
    bool wasDown = false;
    bool running = true;

    auto toast = [&](const std::string& t) { st.say(t); };
    auto resetView = [&]() { rs.init(*sim); cam.init(sim->map.w, sim->map.h, window.getSize()); };

    // Dịch vụ cho các quyền năng của Chúa (công cụ không biết gì về UI hay agent)
    GodServices services;
    services.toast = toast;
    services.toggleOverlay = [&](GodServices::Overlay overlay) {
        switch (overlay) {
            case GodServices::Overlay::KingdomTerritory:
                st.opt.territory = !st.opt.territory;
                toast(st.opt.territory ? "Đã bật hiển thị vùng vương quốc" : "Đã tắt hiển thị vùng vương quốc");
                break;
            case GodServices::Overlay::SettlementTerritories:
                st.opt.settlements = !st.opt.settlements;
                toast(st.opt.settlements ? "Đã bật hiển thị vùng làng/thành phố" : "Đã tắt hiển thị vùng làng/thành phố");
                break;
        }
    };
    services.spawnAgent = [&](int race, float x, float y, const std::string& name, std::string& err) {
        if (tool.mission >= 0) {   // agent nhiệm vụ: đặt được ở mọi nơi
            if (!mission::spawn(*sim, tool.mission, race, x, y, tool.missionCiv, tool.missionTarget, name, err)) return false;
            tool.missionTarget = -1;
            st.say("Đã đặt agent: " + std::string(mission::name(tool.mission)));
            return true;
        }
        try { agentIntegration.spawnExplorerAt(*sim, race, x, y, name); return true; }
        catch (const std::exception& e) { err = e.what(); return false; }
    };
    services.setMissionTarget = [&](int tile) {
        tool.missionTarget = tile;
        tool.tool = "place_agent";
        toast("Đã chọn đích. Bấm lên bản đồ để đặt agent");
    };
    services.spawnRandomAgent = [&](int race, std::string& err) {
        try { agentIntegration.spawnExplorer(*sim, race); return true; }
        catch (const std::exception& e) { err = e.what(); return false; }
    };
    auto afterWorldReplaced = [&]() { agentIntegration.reconcileAfterLoad(*sim); resetView(); st.followAgent = 0; st.selectedBuilding = -1; };
    auto saveSnapshot = [&](int slot) {
        toast(snaps.save(slot, *sim) ? "Đã lưu thế giới vào ô nhớ " + std::to_string(slot) : "Lưu vào ô nhớ thất bại");
    };
    auto loadSnapshot = [&](int slot) {
        if (!snaps.has(slot)) { toast("Ô nhớ " + std::to_string(slot) + " đang trống"); return; }
        try {
            agentIntegration.saveAll();
            if (snaps.load(slot, *sim)) { afterWorldReplaced(); toast(slot == 0 ? "Đã hoàn tác" : "Đã mở ô nhớ " + std::to_string(slot)); }
            else toast("Không mở được ô nhớ " + std::to_string(slot));
        } catch (const std::exception& e) { toast(std::string("Mở ô nhớ thất bại: ") + e.what()); }
    };

    if (!startTool.empty()) { tool.tool = startTool; tool.variant = startVariant; }
    st.opt.currents = showCurrents;
    for (size_t pos = 0; pos < showPanels.size();) {
        size_t e = showPanels.find(',', pos); if (e == std::string::npos) e = showPanels.size();
        if (IPanel* p = PanelRegistry::instance().find(showPanels.substr(pos, e - pos))) p->visible = true;
        pos = e + 1;
    }
    std::string prevTool = tool.tool;
    auto currentTool = [&]() { return ToolRegistry::instance().find(tool.tool); };


    //Vòng lặp chính của game 
    while (running && window.isOpen()) {

        sf::Time dtT = clock.restart();
        float dt = std::min(dtT.asSeconds(), 0.1f);
        fpsAcc += dt; fpsN++;
        if (fpsAcc >= 0.5) { st.fps = (float)(fpsN / fpsAcc); fpsAcc = 0; fpsN = 0; }
        IGodTool* curTool = currentTool();
        const bool panDrag = curTool && curTool->info().panWithLeftDrag;

        sf::Event e;
        while (window.pollEvent(e)) {
            hud.processEvent(window, e);
            if (e.type == sf::Event::Closed) running = false;
            if (!st.showStartScreen) cam.handleEvent(e, hud.wantMouse(), panDrag);
            if (!st.showStartScreen && e.type == sf::Event::KeyPressed && !hud.wantKeyboard()) {
                const auto k = e.key.code;
                if (k == sf::Keyboard::Space) st.paused = !st.paused;
                else if (k == sf::Keyboard::F5) st.reqSave = true;
                else if (k == sf::Keyboard::F9) st.reqLoad = true;
                else if (k == sf::Keyboard::Escape) tool.tool = "inspect";
                else if (k == sf::Keyboard::C) st.opt.currents = !st.opt.currents;
                else if (k >= sf::Keyboard::Num1 && k <= sf::Keyboard::Num3) {
                    const int slot = (int)(k - sf::Keyboard::Num1) + 1;
                    if (e.key.control) st.reqSnapSave = slot; else st.reqSnapLoad = slot;
                }
                else if (k == sf::Keyboard::Equal || k == sf::Keyboard::Add) st.speed = std::min(20.f, st.speed * 2);
                else if (k == sf::Keyboard::Dash || k == sf::Keyboard::Subtract) st.speed = std::max(0.5f, st.speed / 2);
            }
        }
        
        hud.beginFrame(window, dtT);
        if (!st.showStartScreen) {
            cam.update(dt, hud.wantKeyboard());
            cam.panAtEdges(dt, sf::Mouse::getPosition(window), hud.wantMouse());
        }

        // ---- theo dõi agent-RL
        if (!st.showStartScreen && st.followAgent) {
            bool found = false;
            for (size_t i = 0; i < sim->ag.size(); i++)
                if (sim->ag.controllerId[i] == st.followAgent) {
                    cam.center.x += (sim->ag.x[i] - cam.center.x) * std::min(1.f, dt * 6.f);
                    cam.center.y += (sim->ag.y[i] - cam.center.y) * std::min(1.f, dt * 6.f);
                    found = true; break;
                }
            if (!found) st.followAgent = 0;
        }

        // ---- yêu cầu từ HUD
        if (st.reqNewWorld) {
            st.reqNewWorld = false;
            try {
                agentIntegration.resetForNewWorld();
                sim->newWorld((uint64_t)std::max(1, st.seedInput), st.newSize, st.autoSpawnNew,
                              st.worldLayout, st.startingPopulation);
                resetView();
                st.followAgent = 0; st.selectedBuilding = -1;
                toast("Đã tạo thế giới mới");
            } catch (const std::exception& error) {
                toast(std::string("Không tạo được thế giới mới: ") + error.what());
            }
        }
        if (st.reqSpawn) { st.reqSpawn = false; sim->autoSpawn(6); toast("Đã rải thêm dân"); }
        if (st.reqSave) {
            st.reqSave = false;
            try {
                agentIntegration.saveAll();
                toast(saveGame(*sim, (saveDir / "quick.wbs").string()) ? "Đã lưu file (saves/quick.wbs)" : "Lưu thất bại");
            } catch (const std::exception& error) { toast(std::string("Lưu kinh nghiệm agent thất bại: ") + error.what()); }
        }
        if (st.reqLoad) {
            st.reqLoad = false;
            try {
                agentIntegration.saveAll();
                if (loadGame(*sim, (saveDir / "quick.wbs").string())) { afterWorldReplaced(); toast("Đã tải bản lưu file"); }
                else toast("Không tải được bản lưu");
            } catch (const std::exception& error) { toast(std::string("Tải bản lưu thất bại: ") + error.what()); }
        }
        if (st.reqSnapSave > 0) { saveSnapshot(st.reqSnapSave); st.reqSnapSave = 0; }
        if (st.reqSnapLoad > 0) { loadSnapshot(st.reqSnapLoad); st.reqSnapLoad = 0; }
        if (st.reqUndo) { st.reqUndo = false; loadSnapshot(0); }

        // ---- đổi công cụ / công cụ chạy ngay
        if (tool.tool != prevTool) {
            if (IGodTool* old = ToolRegistry::instance().find(prevTool)) old->onDeselected(*sim);
            if (IGodTool* now = currentTool()) now->onSelected(*sim);
            prevTool = tool.tool;
            curTool = currentTool();
        }
        if (!st.reqInstantTool.empty()) {
            if (IGodTool* t = ToolRegistry::instance().find(st.reqInstantTool)) {
                ToolContext ctx{*sim, tool, services, cam.center.x, cam.center.y, true, dt};
                t->use(ctx);
            }
            st.reqInstantTool.clear();
            tool.tool = "inspect";
        }

        // ---- công cụ của Chúa trên bản đồ
        sf::Vector2i mp = sf::Mouse::getPosition(window);
        sf::Vector2f world = cam.pixelToWorld(mp);
        const bool overUi = hud.wantMouse();
        const bool down = sf::Mouse::isButtonPressed(sf::Mouse::Left);
        curTool = currentTool();
        if (!st.showStartScreen && curTool && !overUi && down && sim->inMap(world.x, world.y)) {
            if (curTool->info().panWithLeftDrag) {
                if (!wasDown) {
                    const int bi = sim->map.bldAt[sim->map.idx((int)world.x, (int)world.y)];
                    st.selectedBuilding = (bi >= 0 && sim->blds[bi].alive) ? bi : -1;
                    const int clickedTile = sim->map.idx((int)world.x, (int)world.y);
                    for (const Civ& civ : sim->civs) {
                        if (civ.alive && civ.capital == clickedTile) {
                            st.selectedCiv = civ.id;
                            break;
                        }
                    }
                }
            } else {
                ToolContext ctx{*sim, tool, services, world.x, world.y, !wasDown, dt};
                curTool->use(ctx);
            }
        }
        wasDown = down;

        // ---- mô phỏng (bước cố định, giới hạn thời gian để UI luôn mượt)
        if (!st.paused) {
            accum += dt * st.speed;
            auto t0 = std::chrono::steady_clock::now();
            while (accum >= simDt) {
                agentIntegration.update(*sim);
                sim->step(simDt);
                accum -= simDt;
                if (std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() > 0.014) { accum = 0; break; }
            }
        }

        // ---- vẽ
        window.clear(sf::Color(32, 92, 154));
        rs.flush(*sim);
        rs.draw(window, *sim, cam, st.opt, animClock.getElapsedTime().asSeconds());
        if (!st.showStartScreen && !overUi && curTool && curTool->info().showPreview && !curTool->info().panWithLeftDrag) {
            window.setView(cam.view());
            const bool erase = curTool->info().id == "erase" || curTool->info().id == "bomb";
            rs.drawBrush(window, world, curTool->info().usesBrush ? (float)tool.brush : 1.0f, erase ? sf::Color(255, 80, 80) : sf::Color(255, 255, 255));
            window.setView(window.getDefaultView());
        }
        HudContext hctx{*sim, tool, st, rs, cam, agentIntegration, snaps, hud.assets()};
        hud.draw(hctx);
        if (!st.showStartScreen && !overUi && sim->inMap(world.x, world.y))
            hud.tileTooltip(*sim, (int)world.x, (int)world.y);
        hud.render(window);
        window.display();

        if (!shotPath.empty() && ++shotFrames == 6) {
            sf::Texture tex;
            tex.create(window.getSize().x, window.getSize().y);
            tex.update(window);
            tex.copyToImage().saveToFile(shotPath);
            running = false;
        }
    }
    try {
        agentIntegration.saveAll();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "Không lưu được kinh nghiệm agent: %s\n", error.what());
    }
    hud.shutdown(window);
    window.close();
    return 0;
}
