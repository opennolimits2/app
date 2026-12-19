#include "engine/material.hpp"

#include "engine/material_shader.hpp"

#include <cstdint>

namespace engine {
void MaterialTextures::set_bump_map(FilePath const& map, float scale) {
    bump_map.assign(map);
    bump_map_extra_data = -1;
    bump_height_scale = scale;
    bump_map_options |= BumpMapOption::height_map;
}

void MaterialTextures::set_reflection_map(FilePath const& map) {
    reflection_map.assign(map);
}

void MaterialTextures::set_plain_bump_map(FilePath const& map) {
    bump_map.assign(map);
    bump_height_scale = 1.0f;
    bump_map_extra_data = -1;
    bump_map_options &= ~BumpMapOption::height_map;
}

void MaterialTextures::set_plain_bump_map_extra_data(std::int32_t index) {
    bump_map.clear();
    bump_map_options &= ~BumpMapOption::height_map;
    bump_height_scale = 1.0f;
    bump_map_extra_data = index < 0 ? -1 : index;
}

void MaterialTextures::set_metallic_roughness_map(FilePath const& map) {
    metallic_roughness_map.assign(map);
    metallic_roughness_map_extra_data = -1;
}

void MaterialTextures::set_metallic_roughness_map_extra_data(std::int32_t index) {
    metallic_roughness_map.clear();
    metallic_roughness_map_extra_data = index < 0 ? -1 : index;
}

void MaterialTextures::set_ambient_occlusion_map(FilePath const& map) {
    ambient_occlusion_map.assign(map);
    ambient_occlusion_map_extra_data = -1;
}

void MaterialTextures::set_ambient_occlusion_map_extra_data(std::int32_t index) {
    ambient_occlusion_map.clear();
    ambient_occlusion_map_extra_data = index < 0 ? -1 : index;
}

void MaterialTextures::set_emission_map(FilePath const& map) {
    emission_map.assign(map);
    emission_map_extra_data = -1;
}

void MaterialTextures::set_emission_map_extra_data(std::int32_t index) {
    emission_map.clear();
    emission_map_extra_data = index < 0 ? -1 : index;
}

void MaterialTextures::shrink_to_fit() {
    bump_map.text.shrink_to_fit();
    reflection_map.text.shrink_to_fit();
    metallic_roughness_map.text.shrink_to_fit();
    ambient_occlusion_map.text.shrink_to_fit();
    emission_map.text.shrink_to_fit();
}
}
