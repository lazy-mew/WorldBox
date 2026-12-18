#pragma once

#include <array>
#include <cstddef>

namespace worldbox::agent {

constexpr std::size_t ObservationSize = 32;

struct Observation {
    std::array<float, ObservationSize> features{};
};

} // namespace worldbox::agent
