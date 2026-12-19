#pragma once

#include "engine/color.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace nolimits {
struct SceneObjectLightSource {
    std::string name;
    std::string parent;
    engine::FilePath cookie_texture_path;
    engine::Vector3<float> position;
    engine::Vector3<float> direction{.x = 0.0f, .y = 0.0f, .z = -1.0f};
    engine::Vector3<float> up_vector{.x = 0.0f, .y = 1.0f, .z = 0.0f};
    engine::PackedColor color{.channels = 0xffffffff};
    float range = 1.0f;
    float intensity = 1.0f;
    float spot_cutoff = 30.0f;
    float spot_exponent = 25.0f;
    float halo_z_offset = 0.0f;
    float halo_size = 1.0f;
    float halo_intensity = 1.0f;
    float sample_radius = 0.0f;
    float volume_range = 1.0f;
    float volume_size = 0.0f;
    float volume_intensity = 1.0f;
    std::int32_t node_index = -1;
    bool is_spot = false;
    bool halo_visible = false;
    bool has_volume = false;
    bool effects_only = false;
    bool has_shadow = false;
    bool from_model = false;

    void shrink_to_fit();
};
}
