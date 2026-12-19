#include "engine/collada/animation_channel.hpp"

#include "engine/collada/collada_conversion.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
AnimationChannel::AnimationChannel(std::string const* name, std::vector<double>* times)
    : times(std::move(*times)), name(*name) {}

char const* AnimationChannel::time_line_problem() const {
    if (times.empty()) {
        return "Empty DAE animation time line";
    }
    if (times.front() < 0.0) {
        return "First DAE animation time is negative";
    }
    for (std::size_t index = 1; index < times.size(); ++index) {
        if (times[index] <= times[index - 1]) {
            return "DAE animation times are not strictly increasing";
        }
    }
    return nullptr;
}
}
