#include "engine/environment_state.hpp"

#include "engine/allege.hpp"
#include "engine/env_param.hpp"
#include "engine/render_targets.hpp"
#include "engine/shader_program.hpp"

#include <algorithm>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t no_environment_state = 0;
}

EnvironmentState::EnvironmentState(EnvParam const& parameter)
    : state(parameter.state), parameter_index(parameter.index), count(parameter.register_count), parameters(parameter.values) {
    ASSERT(state != no_environment_state);
}

EnvironmentState::EnvironmentState(std::uint32_t state, std::int32_t parameter_index, std::int32_t count, EnvironmentParameters const& parameters)
    : state(state), parameter_index(parameter_index), count(count), parameters(parameters) {}
}
