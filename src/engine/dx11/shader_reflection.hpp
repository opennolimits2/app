#pragma once

#include "engine/environment_parameters.hpp"
#include "engine/environment_state.hpp"
#include "engine/lowlevelshader/low_level_shader_program.hpp"
#include "engine/universal_render_program.hpp"

#include <cstdint>
#include <vector>

namespace engine::dx11 {
struct StateParameterUsage {
    lowlevelshader::ProgramParameterBinding binding = lowlevelshader::ProgramParameterBinding::none;
    std::int32_t register_offset = -1;
    std::int32_t vector_count = 0;
    bool state_buffer = false;

    bool operator==(StateParameterUsage const&) const = default;
};

struct EnvParameterRange {
    std::int32_t parameter_index = -1;
    std::int32_t count = 0;
    std::int32_t register_offset = -1;
    bool pixel_stage = false;
};

struct HighLevelEnvBinding {
    std::uint32_t state = 0;
    std::int32_t vector_count = 0;
    std::int32_t buffer_register = -1;
    std::int32_t location = -1;
    EnvironmentParameters parameters;
};

enum class EnvParameterReservation : std::int8_t {
    overlapping = -1,
    reserved = 0,
    already_reserved = 1,
};

struct ShaderReflection {
    std::uint32_t vertex_attribute_mask = 0;
    std::uint32_t vertex_output_mask = 0;
    std::uint32_t pixel_input_mask = 0;
    std::uint32_t no_perspective_mask = 0;
    std::uint32_t centroid_mask = 0;
    std::uint32_t pixel_output_mask = 0;
    bool multisample_texture = false;
    std::vector<StateParameterUsage> state_parameter_usages;
    std::vector<EnvParameterRange> env_parameter_ranges;
    std::vector<HighLevelEnvBinding> high_level_env_bindings;

    void add_state_parameter_usage(bool state_buffer, lowlevelshader::ProgramParameterBinding binding, std::int32_t register_offset,
                                   std::int32_t vector_count);
    bool is_state_parameter_used(lowlevelshader::ProgramParameterBinding binding) const;
    EnvParameterReservation reserve_env_parameter_range(std::int32_t parameter_index, std::int32_t count, bool pixel_stage,
                                                        std::int32_t register_offset);
    void add_high_level_env_binding(std::uint32_t state, std::int32_t vector_count, std::int32_t buffer_register, std::int32_t location,
                                    EnvironmentParameters const& parameters);
    std::int32_t env_register(std::int32_t parameter_index) const;
    std::int32_t environment_state_extent(std::vector<EnvironmentState> const& states) const;
    std::int32_t queue_parameter_extent(std::vector<QueueParameter> const& parameters) const;
    std::int32_t high_level_env_binding_extent() const;

    static std::int32_t usage_extent(std::vector<StateParameterUsage> const& usages);
};
}
