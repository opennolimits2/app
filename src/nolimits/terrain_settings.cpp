#include "nolimits/terrain_settings.hpp"

namespace nolimits {
void assign_water_texture_settings(WaterTextureSettings& target, WaterTextureSettings const& source) {
    target.diffuse_texture.assign(source.diffuse_texture);
    target.bump_texture.assign(source.bump_texture);
    target.assign_values(source);
}
}
