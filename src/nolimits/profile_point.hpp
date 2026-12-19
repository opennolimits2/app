#pragma once

#include "engine/vector.hpp"

namespace nolimits {
struct ProfilePoint {
    engine::Vector2<float> position;
    float texture_coordinate = 0;
    engine::Vector2<float> mapped_position;
    engine::Vector2<float> normal;
    bool has_normal = false;

    float segment_length(ProfilePoint const& to) const;
};
}
