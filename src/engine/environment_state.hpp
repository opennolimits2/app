#pragma once

#include "engine/environment_parameters.hpp"

#include <cstdint>

namespace engine {
struct EnvParam;

struct EnvironmentState {
    std::uint32_t state = 0;
    std::int32_t parameter_index = 0;
    std::int32_t count = 0;
    EnvironmentParameters parameters;

    EnvironmentState() = default;
    explicit EnvironmentState(EnvParam const& parameter);
    EnvironmentState(std::uint32_t state, std::int32_t parameter_index, std::int32_t count, EnvironmentParameters const& parameters);
};
}
