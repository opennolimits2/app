#include "engine/material_extra_data.hpp"

#include "engine/high_level_shader_description.hpp"
#include "engine/material_shader.hpp"

#include <memory>
#include <vector>

namespace engine {
std::unique_ptr<MaterialExtraData> MaterialExtraData::clone() const {
    auto result = std::make_unique<MaterialExtraData>();
    result->textures = textures;
    result->vectors = vectors;
    result->high_level_program = high_level_program;
    result->main_texture_index = main_texture_index;
    result->render_cache = render_cache;
    return result;
}

MaterialExtraData::~MaterialExtraData() = default;
}
