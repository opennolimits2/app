#pragma once

#include "engine/color_gradient.hpp"
#include "engine/sky_item_entity.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace engine {
struct Shader;

struct SunFlareElement {
    std::int32_t texture_index = 0;
    Vector4<float> parameters;
    float scale = 0;
};

struct SunEntity : SkyItemEntity {
    SunEntity();
    ~SunEntity() override;
    void tick_in_parallel(TickEntityData const* data) override;
    bool name(std::string* path) override;
    void apply_angles(float new_elevation, float new_azimuth) override;

    std::array<SunFlareElement, 11> flare_elements;
    std::shared_ptr<Shader> flare_shader;
    std::shared_ptr<Shader> glow_shader;
    std::array<std::shared_ptr<Shader>, 6> flare_shaders;
    Vector3<float> first_horizon_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    Vector3<float> second_horizon_color = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    Vector3<float> camera_position;
    Vector3<float> camera_forward;
    Vector3<float> world_position;
    Vector2<float> glow_extent = {.x = 1.0f, .y = 1.0f};
    Vector2<float> flare_range = {.x = 1.0f, .y = 1.7f};
    float horizon_elevation = -100.0f;
    float visibility = 0;
    float displayed_visibility = 0;
    float flare_intensity = 1.0f;
    float glow_intensity = 0.0f;
    bool flare_ready = false;
    bool glow_ready = false;
    bool projected = false;
    ColorGradient gradient;
};
}
