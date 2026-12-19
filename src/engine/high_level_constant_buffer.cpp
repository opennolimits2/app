#include "engine/high_level_shader_description.hpp"

#include "engine/material_shader.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine {
std::int32_t HighLevelConstantBuffer::uniform_offset(std::string const& uniform_name) const {
    std::int32_t offset = 0;
    for (auto const& uniform : uniforms) {
        if (uniform.name == uniform_name) {
            return offset;
        }
        offset += uniform.array_size == -1 ? 1 : uniform.array_size;
    }
    return -1;
}

void HighLevelConstantBuffer::declare_uniform(char const* uniform_name, std::int32_t array_size) {
    auto& uniform = uniforms.emplace_back();
    uniform.name.assign(uniform_name);
    uniform.array_size = array_size;
}
}
