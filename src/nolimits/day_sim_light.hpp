#pragma once

#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct SkyLightSource {
    engine::Vector3<float> direction;
    float strength = 0;
    engine::Vector3<float> specular;
};

struct DaySimLight {
    SkyLightSource source;
    engine::Vector3<float> diffuse;
    engine::Vector3<float> ambient;
    bool enabled = false;

    float sky_light_source_intensity() const;
};
}
