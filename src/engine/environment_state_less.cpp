#include "engine/environment_state_less.hpp"

#include "engine/environment_state.hpp"
#include "engine/render_targets.hpp"

#include <cstdint>

namespace engine {
bool EnvironmentStateLess::operator()(EnvironmentState const& first, EnvironmentState const& second) const {
    if (first.state != second.state) {
        return static_cast<std::int32_t>(first.state) < static_cast<std::int32_t>(second.state);
    }
    if (first.parameter_index != second.parameter_index) {
        return first.parameter_index < second.parameter_index;
    }
    return first.count < second.count;
}
}
