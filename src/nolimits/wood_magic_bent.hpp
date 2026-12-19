#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/matrix.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/vector.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/wood_magic.hpp"

#include <cstdint>

namespace nolimits {
struct WoodMagicBent {
    engine::Matrix4x3rm<double> frame;
    StepCoord step_coord;
    double distance;
    engine::Vector3<double> position;
    engine::Vector3<float> right;
    float rotation;
    float tilt;
    std::int32_t style_index;
    WoodMagicBraceEnd front;
    WoodMagicBraceEnd back;
    engine::Vector3<float> forward;
    std::int32_t first_node;
    std::int32_t second_node;
    std::int32_t third_node;
    std::int32_t fourth_node;
    engine::Vector3<float> front_post_end;
    engine::Vector3<float> back_post_end;
    bool has_front_post_end;
    bool has_back_post_end;
    bool left_handrails;
    bool right_handrails;
    bool left_catwalks;
    bool right_catwalks;
    WoodMagicBentShape shape;

    float brace_slope(float numerator) const;
};
}
