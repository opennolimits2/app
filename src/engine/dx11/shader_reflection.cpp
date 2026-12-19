#include "engine/dx11/shader_reflection.hpp"

#include "engine/allege.hpp"

#include <algorithm>

namespace engine::dx11 {
void ShaderReflection::add_state_parameter_usage(bool state_buffer, lowlevelshader::ProgramParameterBinding binding, std::int32_t register_offset,
                                                 std::int32_t vector_count) {
    state_parameter_usages.push_back(
        {.binding = binding, .register_offset = register_offset, .vector_count = vector_count, .state_buffer = state_buffer});
}

bool ShaderReflection::is_state_parameter_used(lowlevelshader::ProgramParameterBinding binding) const {
    return std::any_of(state_parameter_usages.begin(), state_parameter_usages.end(),
                       [&](StateParameterUsage const& usage) { return usage.binding == binding; });
}

EnvParameterReservation ShaderReflection::reserve_env_parameter_range(std::int32_t parameter_index, std::int32_t count, bool pixel_stage,
                                                                      std::int32_t register_offset) {
    for (auto const& range : env_parameter_ranges) {
        if (range.pixel_stage != pixel_stage) {
            continue;
        }
        if (range.parameter_index == parameter_index && range.count + range.parameter_index == parameter_index + count) {
            return EnvParameterReservation::already_reserved;
        }
        auto const starts_inside = parameter_index <= range.parameter_index && range.parameter_index < parameter_index + count;
        auto const covers_start = range.parameter_index <= parameter_index && parameter_index < range.count + range.parameter_index;
        if (starts_inside || covers_start) {
            return EnvParameterReservation::overlapping;
        }
    }
    env_parameter_ranges.push_back(
        {.parameter_index = parameter_index, .count = count, .register_offset = register_offset, .pixel_stage = pixel_stage});
    return EnvParameterReservation::reserved;
}

void ShaderReflection::add_high_level_env_binding(std::uint32_t state, std::int32_t vector_count, std::int32_t buffer_register, std::int32_t location,
                                                  EnvironmentParameters const& parameters) {
    high_level_env_bindings.push_back(
        {.state = state, .vector_count = vector_count, .buffer_register = buffer_register, .location = location, .parameters = parameters});
}

std::int32_t ShaderReflection::env_register(std::int32_t parameter_index) const {
    for (auto const& range : env_parameter_ranges) {
        if (range.parameter_index <= parameter_index && parameter_index < range.parameter_index + range.count) {
            return parameter_index + (range.register_offset - range.parameter_index);
        }
    }
    return -1;
}

std::int32_t ShaderReflection::environment_state_extent(std::vector<EnvironmentState> const& states) const {
    std::int32_t extent = 0;
    for (auto const& state : states) {
        auto const location = env_register(state.parameter_index);
        if (location == -1) {
            continue;
        }
        extent = std::max(extent, state.count + location);
    }
    return extent;
}

std::int32_t ShaderReflection::queue_parameter_extent(std::vector<QueueParameter> const& parameters) const {
    std::int32_t extent = 0;
    for (auto const& parameter : parameters) {
        if (parameter.count <= 0) {
            continue;
        }
        auto const location = env_register(static_cast<std::int32_t>(parameter.environment_index));
        if (location == -1) {
            continue;
        }
        extent = std::max(extent, parameter.count + location);
    }
    return extent;
}

std::int32_t ShaderReflection::high_level_env_binding_extent() const {
    std::int32_t extent = 0;
    for (auto const& binding : high_level_env_bindings) {
        if (binding.location < 0 || binding.vector_count <= 0) {
            continue;
        }
        extent = std::max(extent, binding.location + binding.vector_count);
    }
    return extent;
}

std::int32_t ShaderReflection::usage_extent(std::vector<StateParameterUsage> const& usages) {
    std::int32_t extent = 0;
    for (auto const& usage : usages) {
        ASSERT(!usage.state_buffer);
        ASSERT(usage.register_offset >= 0);
        ASSERT(usage.vector_count > 0);
        extent = std::max(extent, usage.register_offset + usage.vector_count);
    }
    return extent;
}
}
