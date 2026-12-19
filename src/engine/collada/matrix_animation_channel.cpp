#include "engine/collada/matrix_animation_channel.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
MatrixAnimationChannel::MatrixAnimationChannel(std::string const* name, std::vector<double>* times,
                                               std::vector<Matrix4x4<double>>* values)
    : AnimationChannel(name, times), values(std::move(*values)) {}
}
