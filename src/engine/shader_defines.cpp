#include "engine/shader_defines.hpp"

#include "engine/allege.hpp"
#include "engine/material_shader.hpp"
#include "engine/render_program_parser.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine {

void ShaderDefines::define(char const* name) {
    std::string key(name);
    values[std::move(key)].cleared();
}

void ShaderDefines::define_named(std::string const& name) {
    values[name].cleared();
}

void ShaderDefines::define_with_value(char const* name, std::string const& value) {
    std::string key(name);
    values[std::move(key)].cleared().tokenize(value.c_str());
}

void ShaderDefines::define_with_text(char const* name, char const* value) {
    std::string key(name);
    values[std::move(key)].cleared().tokenize(value);
}

void ShaderDefines::define_named_with_value(std::string const& name, std::string const& value) {
    values[name].cleared().tokenize(value.c_str());
}

void ShaderDefines::define_named_with_text(std::string const& name, char const* value) {
    values[name].cleared().tokenize(value);
}

namespace {
constexpr std::array<char const*, 3> MSAA_MODE_DEFINES = {"NO_MSAA", "MSAA_PIXEL", "MSAA_SAMPLE"};
}

void add_msaa_mode_define(engine::ShaderDefineSet* defines, std::int32_t mode) {
    ASSERT(static_cast<std::uint32_t>(mode) < MSAA_MODE_DEFINES.size());
    auto const* name = MSAA_MODE_DEFINES[static_cast<std::size_t>(mode)];
    defines->vertex.define(name);
    defines->fragment.define(name);
}

void ShaderDefines::merge_defines_stack(std::vector<ShaderDefines> const& stack) {
    if (stack.empty()) {
        values.clear();
        return;
    }
    if (&stack.front() != this) {
        values = stack.front().values;
    }
    for (std::size_t index = 1; index < stack.size(); ++index) {
        for (auto const& [name, value] : stack[index].values) {
            values.erase(name);
            values.emplace(name, value);
        }
    }
}
}
