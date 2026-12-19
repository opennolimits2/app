#pragma once

#include "engine/pixel_format.hpp"

#include <cstdint>

namespace engine {

struct RenderOptions {
    PixelFormat deferred_normal_format = PixelFormat::rgba8;
    bool water_rendering = false;
    bool water_reflection = false;
    bool sun_shafts = true;
    bool bloom = true;
    bool ambient_occlusion = false;
    bool separate_emission = false;
    bool no_direct_write = false;
    float bloom_intensity = 0.0f;

    static RenderOptions& instance();
};

}
