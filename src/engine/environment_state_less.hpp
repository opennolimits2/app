#pragma once

#include "engine/environment_state.hpp"

namespace engine {
struct EnvironmentStateLess {
    bool operator()(EnvironmentState const& first, EnvironmentState const& second) const;
};
}
