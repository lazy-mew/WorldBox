#include "systems/OceanCurrents.hpp"

#include <algorithm>
#include <cmath>

#include "core/Types.hpp"

namespace wb {

void OceanCurrents::init(uint64_t seed, int mapW, int mapH) {
    w_ = std::max(1, mapW); h_ = std::max(1, mapH);
    Rng r(seed * 2654435761ULL + 99);
    for (int k = 0; k < kTerms; k++) {
        amp_[k] = r.rf(0.6f, 1.0f) / (1.0f + 0.35f * k);
        kx_[k] = (float)r.range(1, 4);              // số "xoáy" theo mỗi trục
        ky_[k] = (float)r.range(1, 4);
        px_[k] = r.rf(0.f, 6.2832f);
        py_[k] = r.rf(0.f, 6.2832f);
        drift_[k] = r.rf(-0.012f, 0.012f);         // xoáy trôi rất chậm theo thời gian
    }
    float mx = 1e-4f;                                // chuẩn hoá để độ lớn tối đa = 1
    for (int j = 0; j < 48; j++)
        for (int i = 0; i < 48; i++) {
            Flow f = raw(i * w_ / 48.f, j * h_ / 48.f, 0);
            mx = std::max(mx, std::sqrt(f.x * f.x + f.y * f.y));
        }
    norm_ = 1.0f / mx;
}

Flow OceanCurrents::raw(float x, float y, double t) const {
    // ψ = Σ a·sin(kx·X + φx)·sin(ky·Y + φy);  u = ∂ψ/∂Y,  v = -∂ψ/∂X   (X = 2π·x/W, Y = 2π·y/H)
    const float X = 6.2831853f * x / w_, Y = 6.2831853f * y / h_;
    Flow f;
    for (int k = 0; k < kTerms; k++) {
        const float ph = (float)(t * drift_[k]);
        const float ax = kx_[k] * X + px_[k] + ph, ay = ky_[k] * Y + py_[k] - ph;
        f.x += amp_[k] * ky_[k] * std::sin(ax) * std::cos(ay);
        f.y -= amp_[k] * kx_[k] * std::cos(ax) * std::sin(ay);
    }
    return f;
}

Flow OceanCurrents::flow(float x, float y, double t) const {
    if (!enabled) return {};
    Flow f = raw(x, y, t);
    const float s = norm_ * strength;
    f.x *= s; f.y *= s;
    const float m = std::sqrt(f.x * f.x + f.y * f.y);
    if (m > 1.0f) { f.x /= m; f.y /= m; }
    return f;
}

float OceanCurrents::speedFactor(const Flow& f, float dx, float dy) {
    const float d = std::sqrt(dx * dx + dy * dy);
    if (d < 1e-5f) return 1.0f;
    const float along = (f.x * dx + f.y * dy) / d;   // thành phần dòng chảy theo hướng đi: -1..1
    return std::clamp(1.0f + 0.8f * along, 0.25f, 1.8f);
}

}  // namespace wb
