#pragma once

#include "engine/file_path.hpp"
#include "engine/universal_render_program.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::renderprogramparser {
struct EnvironmentStateRequest {
    EnvironmentParameters parameters;
    std::uint32_t state = 0;
    std::int32_t register_count = 0;
    std::size_t parameter_count = 0;
    bool failed = false;
    void resolve_user_state(char const* suffix);
};
}
