#pragma once

#include "engine/environment_state.hpp"

#include <cstdint>
#include <vector>

namespace engine {
struct UniversalRenderProgramEnvStateOptimizerCallback {
    static constexpr std::uint32_t SINGLE_ENVIRONMENT_STATE = 0x3a;
    static constexpr std::uint32_t RANGED_ENVIRONMENT_STATE = 0x3b;

    virtual ~UniversalRenderProgramEnvStateOptimizerCallback() = default;
    virtual bool keeps(EnvironmentState const* state) const = 0;
    virtual bool merges(EnvironmentState const* first, EnvironmentState const* second) const = 0;

    void optimize(std::vector<EnvironmentState>* states) const;
};
}
