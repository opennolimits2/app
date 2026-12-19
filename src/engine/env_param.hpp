#pragma once

#include "engine/environment_state.hpp"
#include "engine/shader_defines.hpp"
#include "engine/temp_c_string.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct EnvParam {
    EnvironmentParameters values;
    char const* name = "";
    std::int32_t index = -1;
    std::int32_t register_count = 0;
    std::int32_t name_suffix = -1;
    std::uint32_t state = 0;
    TempCString<128> name_buffer;

    void set_generated_name(char const* text, std::uint32_t generated_state, std::int32_t generated_register_count);
    void describe(char const* new_name, std::uint32_t new_state, std::int32_t new_register_count, std::int32_t new_name_suffix);
    char const* resolved_name() const;
    bool has_name() const;
    void push_to(std::vector<EnvironmentState>& states) const;
    bool register_parameter(std::int32_t& next_index, ShaderDefines& defines);
};
}
