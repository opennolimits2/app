#include "nolimits/application.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_intern.hpp"

#include <memory>

namespace nolimits {
namespace {
constexpr float WATER_LEVEL_SCALE = 0.23f;
constexpr float WATER_CLIP_OFFSET = 0.01f;
}

std::shared_ptr<engine::Shader> const* require_shader(std::shared_ptr<engine::Shader> const* shader) {
    if (*shader == nullptr) {
        engine::report_error("A required shader could not be created", false);
    }
    return shader;
}

engine::Vector4<float> water_clip_plane(Terrain const* terrain) {
    auto const level = terrain == nullptr ? 0.0f : terrain->water.wave_strength * WATER_LEVEL_SCALE;
    return {.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = -((0.0f - level) + -WATER_CLIP_OFFSET)};
}

engine::Vector4<float> water_reflection_clip_plane(Terrain const* terrain, bool above_water) {
    auto const level = terrain == nullptr ? 0.0f : terrain->water.wave_strength * WATER_LEVEL_SCALE;
    auto const above_offset = -(-WATER_CLIP_OFFSET - level);
    auto const below_offset = level + WATER_CLIP_OFFSET;
    return {
        .x = 0.0f,
        .y = above_water ? 1.0f : -1.0f,
        .z = 0.0f,
        .w = above_water ? above_offset : below_offset,
    };
}
}
