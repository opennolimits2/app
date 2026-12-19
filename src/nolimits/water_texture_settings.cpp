#include "nolimits/water_texture_settings.hpp"

#include "engine/file_path.hpp"

#include <cstddef>
#include <memory>

namespace nolimits {
WaterTextureSettings::WaterTextureSettings() {
    assign_defaults();
}

void WaterTextureSettings::assign_defaults() {
    diffuse_texture = engine::FilePath("intern:data/textures/water/waterdiffuse.jpg");
    bump_texture = engine::FilePath("intern:data/textures/water/waterbump.png");
    reflection = 0.86f;
    density = 0.8f;
    wave_strength = 0.3f;
    diffuse_repeats = 0.06f;
    bump_repeats = 0.08f;
    height_map_scale = 10.0f;
    enabled = true;
}

void WaterTextureSettings::assign_values(WaterTextureSettings const& source) {
    wave_strength = source.wave_strength;
    diffuse_repeats = source.diffuse_repeats;
    bump_repeats = source.bump_repeats;
    height_map_scale = source.height_map_scale;
    reflection = source.reflection;
    density = source.density;
    enabled = source.enabled;
}
}
