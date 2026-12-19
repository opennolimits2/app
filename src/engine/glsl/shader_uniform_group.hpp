#pragma once

#include "engine/glsl/program_group_item.hpp"
#include "engine/glsl/shader_type.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace engine::glsl {
struct ShaderUniformGroup {
    std::string name;
    std::vector<ProgramGroupItem> items;
    std::int32_t total_vector_count = 0;
    std::string block_name;
    ShaderType shader_type = ShaderType::vertex;
    bool environment_range = false;
};
}
