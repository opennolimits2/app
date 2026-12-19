#include "engine/collada/matrix_component_animation_channel.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
MatrixComponentAnimationChannel::MatrixComponentAnimationChannel(std::string const* name, std::int32_t row, std::int32_t column,
                                                                 std::vector<double>* times, std::vector<double>* values)
    : AnimationChannel(name, times), values(std::move(*values)), row(row), column(column) {}
}
