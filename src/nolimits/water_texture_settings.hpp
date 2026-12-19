#pragma once

#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct WaterTextureSettings {
    engine::FilePath diffuse_texture;
    engine::FilePath bump_texture;
    float wave_strength;
    float diffuse_repeats;
    float bump_repeats;
    float height_map_scale;
    float reflection;
    float density;
    bool enabled;

    WaterTextureSettings();
    void assign_defaults();
    void assign_values(WaterTextureSettings const& source);
};

}
