#include "engine/high_level_shader_description.hpp"

#include "engine/allege.hpp"
#include "engine/material_shader.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
HighLevelShaderStage& HighLevelShaderDescriptionContent::stage_at(ShaderStage stage) {
    if (stage == ShaderStage::pixel) {
        return pixel;
    }
    if (stage != ShaderStage::vertex) {
        Tools::intern_error("unknown shader type");
    }
    return vertex;
}

HighLevelConstantBuffer const* HighLevelShaderDescriptionContent::find_constant_buffer(std::string const& name) const {
    for (auto const* stage : {&vertex, &pixel}) {
        for (auto const& buffer : stage->constant_buffers) {
            if (buffer.name == name) {
                return &buffer;
            }
        }
    }
    return nullptr;
}

void HighLevelShaderDescriptionContent::declare_texture_of_type(char const* name, HighLevelTextureType type) {
    auto& texture = pixel.textures.emplace_back();
    texture.name.assign(name);
    texture.type = type;
}

char const* HighLevelShaderDescriptionContent::variable_type(std::array<char const*, 3> const& table, char const* vector_type, std::int32_t component_count) {
    auto const index = static_cast<std::uint32_t>(component_count) - 1;
    if (index > 2) {
        return vector_type;
    }
    return table[index];
}
}
