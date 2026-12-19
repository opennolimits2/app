#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
enum class BeamType {
    none = 0,
    pipe = 1,
    looping_box_beam = 2,
    l_beam = 3,
    i_beam = 4,
    box_beam = 5,
    wooden_beam = 6,
    wooden_catwalk = 7,
    c_beam = 8,
    steel_cable = 9,
    steel_spine = 10,
    rounded_hollow_beam = 11,
    hollow_beam = 12,
};

struct BeamTypeDescription {
    BeamType type = BeamType::none;
    char const* width_label = nullptr;
    char const* height_label = nullptr;
    bool snaps_to_profiles = false;
    bool rectangular = false;
};

struct BeamProfile {
    char const* name = nullptr;
    BeamType type = BeamType::none;
    float width = 0;
    float height = 0;
};

using BeamProfiles = std::array<BeamProfile, 33>;
using BeamTypeDescriptions = std::array<BeamTypeDescription const*, 10>;

std::int32_t snap_beam_profile(BeamType type, float width, float height, bool keeps_size, engine::Vector2<float>* size);
}
