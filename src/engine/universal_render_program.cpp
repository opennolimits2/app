#include "engine/universal_render_program.hpp"

#include "engine/render_targets.hpp"

#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t first_object_environment_state = 0x18;
constexpr std::uint32_t OBJECT_ENVIRONMENT_STATE_COUNT = 0x24;
}

bool is_object_environment_state(std::uint32_t state) {
    return state - first_object_environment_state < OBJECT_ENVIRONMENT_STATE_COUNT;
}
}
