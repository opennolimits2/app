#pragma once

#include "engine/glsl/shader_reflection.hpp"
#include "engine/lowlevelshader/contains_name.hpp"
#include "engine/lowlevelshader/instruction.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/lowlevelshader/register.hpp"

#include <array>
#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace engine::glsl {

struct GLSLGeneratorOptions {
    std::uint32_t gl_version = 0;
    std::uint32_t max_color_attachments = 0;
    bool explicit_layouts = false;
    bool uniform_blocks = false;
    std::array<std::int32_t, 3> uniform_block_bindings{-1, -1, -1};
    bool vulkan = false;
    bool convert_depth_range = false;
    std::uint32_t environment_range_vectors = 0;
    std::uint32_t environment_base_location = 0;
};

enum class VariableType : std::uint8_t {
    vector = 1,
    array = 2,
    sampler_2d = 9,
    sampler_cube = 10,
    sampler_shadow = 11,
    sampler_2d_ms = 12,
};

struct GLSLVariable {
    std::string name;
    std::int32_t component_count = 0;
    std::int32_t element_count = 0;
    bool level_zero = false;
    std::int32_t base_offset = 0;
    VariableType type{};
};

}
