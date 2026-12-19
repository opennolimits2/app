#pragma once

#include "engine/file_path.hpp"
#include "engine/render_program_expression.hpp"
#include "engine/universal_render_program.hpp"

#include <cstdint>
#include <string>

namespace engine::renderprogramparser {
struct UniformBufferItem : InternObject {
    std::string name;
    std::int32_t count = -1;

    UniformBufferItem(char const* name, std::int32_t count) : name(name), count(count) {
    }
};
}
