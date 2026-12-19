#pragma once

#include "engine/color_channel_mask.hpp"
#include "engine/environment_parameters.hpp"
#include "engine/file_path.hpp"
#include "engine/flags.hpp"
#include "engine/high_level_shader_description.hpp"
#include "engine/pass_light_type.hpp"
#include "engine/pixel_format.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/shader_defines.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

enum class BlendFactor : std::uint8_t;
struct EnvParam;
struct JobState;
struct Material;
struct Texture;

struct QueueParameter {
    std::uint32_t environment_index = 0;
    std::uint32_t parameter_index = 0;
    std::int32_t count = 0;
};

bool is_object_environment_state(std::uint32_t state);

enum class SamplerFilterType : std::uint8_t {
    unspecified = 0,
    linear = 1,
    point = 2,
    linear_shadow = 3,
    point_shadow = 4,
};

enum class TextureBindingType : std::uint8_t {
    none = 0,
    animated = 1,
    queued_texture = 2,
    texture_slot = 3,
    texture = 4,
    queued_pair = 5,
    queued_unit = 6,
};

struct SamplerBinding {
    SamplerFilterType filter_level = SamplerFilterType::unspecified;
    bool clamp_s = false;
    bool clamp_t = false;
    bool clamp_r = false;
    std::string name;
};

struct AttributeName {
    std::string name;
    std::int32_t location = 0;
};

struct UniformBlockBinding {
    std::string name;
    std::string block_name;
    std::uint32_t state = 0;
    std::uint32_t parameter_index = 0;
    EnvironmentParameters parameters;
};

enum class RenderPassKind : std::uint32_t {
    depth = 0,
    shadow_map = 1,
    deferred = 2,
    forward = 3,
    point_spot_light = 4,
    spot_shadow_light = 5,
    spot_cookie_light = 6,
    spot_shadow_cookie_light = 7,
    refraction_mark = 8,
};

enum class FogOption : std::uint8_t {
    none = 0,
    fog = 1,
    ground_fog = 2,
};

enum class LightOption : std::uint8_t {
    ignore_lights = 0,
    without_lights = 1,
    with_lights = 2,
};

enum class StencilOperation : std::uint8_t {
    keep = 0,
    replace = 1,
    increment = 2,
};

}
