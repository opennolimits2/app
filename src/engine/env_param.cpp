#include "engine/env_param.hpp"

#include "engine/render_program_environment.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

namespace engine {
namespace {
constexpr std::size_t ENV_TEXT_CAPACITY = 0x32;
}

void EnvParam::describe(char const* new_name, std::uint32_t new_state, std::int32_t new_register_count, std::int32_t new_name_suffix) {
    state = new_state;
    name = new_name;
    register_count = new_register_count;
    name_suffix = new_name_suffix;
}

char const* EnvParam::resolved_name() const {
    return name == nullptr ? name_buffer.c_str() : name;
}

bool EnvParam::has_name() const {
    return *resolved_name() != 0;
}

void EnvParam::push_to(std::vector<EnvironmentState>& states) const {
    if (index == -1) {
        return;
    }
    states.emplace_back(*this);
}

void EnvParam::set_generated_name(char const* text, std::uint32_t generated_state, std::int32_t generated_register_count) {
    state = generated_state;
    register_count = generated_register_count;
    name = nullptr;
    name_buffer.clear();
    name_buffer.append(text);
    name_suffix = -1;
}

bool EnvParam::register_parameter(std::int32_t& next_index, ShaderDefines& defines) {
    if (index != -1) {
        return false;
    }
    auto const assigned_index = next_index;
    index = assigned_index;
    next_index = register_count + assigned_index;
    if (*resolved_name() == 0) {
        throw_runtime_exception("EnvParam without name");
    }
    if (register_count <= 0) {
        throw_runtime_exception("EnvParam with invalid num");
    }
    std::array<char, ENV_TEXT_CAPACITY> text{};
    if (register_count == 1) {
        std::snprintf(text.data(), text.size(), "program.env[%d]", assigned_index);
    } else {
        std::snprintf(text.data(), text.size(), "{ program.env[%d..%d] }", assigned_index, register_count + assigned_index - 1);
    }
    if (name_suffix < 0) {
        defines.define_with_text(resolved_name(), text.data());
        return true;
    }
    std::string suffixed_name;
    format_text(suffixed_name, "%s%d", resolved_name(), name_suffix);
    defines.define_named_with_text(suffixed_name, text.data());
    return true;
}
}
