#include "ui/HudAssets.hpp"

#include <algorithm>

namespace wb {

ImTextureID HudAssets::handle(const sf::Texture& t) {
    return reinterpret_cast<ImTextureID>(static_cast<intptr_t>(t.getNativeHandle()));
}

namespace {
struct Run { int a, b; };
std::vector<Run> runs(const std::vector<int>& v) {
    std::vector<Run> out; int s = -1;
    for (int i = 0; i <= (int)v.size(); i++) {
        const bool on = i < (int)v.size() && v[i] > 0;
        if (on && s < 0) s = i;
        if (!on && s >= 0) { out.push_back({s, i - 1}); s = -1; }
    }
    return out;
}
sf::IntRect trim(const sf::Image& img, sf::IntRect cell) {
    int x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1;
    for (int y = cell.top; y < cell.top + cell.height; y++)
        for (int x = cell.left; x < cell.left + cell.width; x++)
            if (img.getPixel(x, y).a > 20) { x0 = std::min(x0, x); y0 = std::min(y0, y); x1 = std::max(x1, x); y1 = std::max(y1, y); }
    if (x1 < 0) return cell;
    return {x0, y0, x1 - x0 + 1, y1 - y0 + 1};
}
}  // namespace

// Cắt icon: (a) detectBands: tách theo dải hàng rồi theo cột có điểm ảnh (icon không thẳng lưới đều),
// (b) ngược lại: chia lưới cols x rows rồi cắt sát viền từng ô.
bool HudAssets::loadSheet(const std::filesystem::path& file, int cols, int rows, bool detectBands, Sheet& out) {
    sf::Image img;
    if (!img.loadFromFile(file.string())) return false;
    if (!out.tex.loadFromImage(img)) return false;
    out.tex.setSmooth(false);
    const int W = (int)img.getSize().x, H = (int)img.getSize().y;
    out.cols = cols;
    if (detectBands) {
        std::vector<int> rowSum(H, 0);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) rowSum[y] += img.getPixel(x, y).a > 20;
        for (const Run& r : runs(rowSum)) {
            if (r.b - r.a < 24) continue;
            std::vector<int> colSum(W, 0);
            for (int x = 0; x < W; x++) for (int y = r.a; y <= r.b; y++) colSum[x] += img.getPixel(x, y).a > 20;
            for (const Run& c : runs(colSum)) if (c.b - c.a >= 24) out.rects.push_back({c.a, r.a, c.b - c.a + 1, r.b - r.a + 1});
        }
        if ((int)out.rects.size() == cols * rows) { out.ok = true; return true; }
        out.rects.clear();
    }
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            out.rects.push_back(trim(img, {c * W / cols, r * H / rows, W / cols, H / rows}));
    out.ok = true;
    return true;
}

bool HudAssets::load(const std::filesystem::path& dir) {
    dir_ = dir;
    loadUi(dir / "ui_button.png", buttonTex_, uiButton_);
    loadUi(dir / "ui_topbar.png", topbarTex_, uiTopbar_);
    loadUi(dir / "ui_window.png", windowTex_, uiWindow_);
    loadUi(dir / "ui_nameplate.png", nameplateTex_, uiNameplate_);
    loadUi(dir / "ui_icons.png", iconsTex_, uiIcons_);
    loadUi(dir / "agent_marker.png", markerTex_, agentMarker_);
    loadUi(dir / "ui_node.png", nodeTex_, uiNode_);
    loadUi(dir / "ui_domains.png", domainsTex_, uiDomains_);
    loadUi(dir / "ui_pips.png", pipsTex_, uiPips_);
    hasBar_ = barTex_.loadFromFile((dir / "bar.png").string());
    if (hasBar_) barTex_.setSmooth(false);
    struct Spec { const char* name; int cols, rows; bool bands; };
    for (const Spec& sp : {Spec{"tools", 6, 2, true}, Spec{"animals", 6, 4, false}, Spec{"human", 5, 4, false},
                           Spec{"king", 2, 4, false}, Spec{"emotion", 6, 4, false}}) {
        Sheet sh;
        if (loadSheet(dir / (std::string(sp.name) + ".png"), sp.cols, sp.rows, sp.bands, sh)) sheets_[sp.name] = std::move(sh);
    }
    return hasBar_;
}

IconImage HudAssets::icon(const IconRef& ref) const {
    IconImage out;
    if (!ref.sheet) return out;
    auto it = sheets_.find(ref.sheet);
    if (it == sheets_.end() || !it->second.ok) return out;
    const Sheet& sh = it->second;
    const size_t idx = (size_t)ref.row * sh.cols + ref.col;
    if (idx >= sh.rects.size()) return out;
    const sf::IntRect& r = sh.rects[idx];
    const float tw = (float)sh.tex.getSize().x, th = (float)sh.tex.getSize().y;
    out.tex = handle(sh.tex);
    out.uv0 = {r.left / tw, r.top / th};
    out.uv1 = {(r.left + r.width) / tw, (r.top + r.height) / th};
    out.aspect = (float)r.width / std::max(1, r.height);
    return out;
}

bool HudAssets::loadUi(const std::filesystem::path& file, sf::Texture& tex, UiImage& out) {
    if (!tex.loadFromFile(file.string())) return false;
    tex.setSmooth(false);
    out.tex = handle(tex);
    out.w = (int)tex.getSize().x; out.h = (int)tex.getSize().y;
    return true;
}

IconImage HudAssets::fileIcon(const std::string& name) const {
    auto it = fileIcons_.find(name);
    if (it == fileIcons_.end()) {
        it = fileIcons_.emplace(name, sf::Texture()).first;
        const auto file = dir_ / "icons" / (name + ".png");
        if (std::filesystem::exists(file) && it->second.loadFromFile(file.string())) it->second.setSmooth(false);
    }
    IconImage out;
    if (it->second.getSize().x) out.tex = handle(it->second);
    return out;
}

IconImage HudAssets::uiIcon(int index) const {
    IconImage r;
    if (!uiIcons_.valid() || index < 0 || index >= IconCount) return r;
    r.tex = uiIcons_.tex;
    r.uv0 = {index * 48.f / uiIcons_.w, 0.f};
    r.uv1 = {(index + 1) * 48.f / uiIcons_.w, 1.f};
    return r;
}

IconImage HudAssets::bar() const {
    IconImage out;
    if (hasBar_) out.tex = handle(barTex_);
    return out;
}

}  // namespace wb
