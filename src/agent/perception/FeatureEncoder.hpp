#pragma once

#include <algorithm>
#include <cmath>

namespace worldbox::agent {

class FeatureEncoder {
public:
    static float normalized(float value, float minimum, float maximum) noexcept {
        if (!std::isfinite(value) || !std::isfinite(minimum) ||
            !std::isfinite(maximum) || maximum <= minimum) {
            return 0.0F;
        }
        return std::clamp((value - minimum) / (maximum - minimum), 0.0F, 1.0F);
    }

    static float signedNormalized(float value, float scale) noexcept {
        if (!std::isfinite(value) || scale <= 0.0F) {
            return 0.0F;
        }
        return std::clamp(value / scale, -1.0F, 1.0F);
    }
};

} // namespace worldbox::agent
