#include "engine/collada/scale_xyz_animation_channel.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
ScaleXYZAnimationChannel::ScaleXYZAnimationChannel(std::string const* name, std::vector<double>* times, std::vector<double>* x,
                                                   std::vector<double>* y, std::vector<double>* z)
    : AnimationChannel(name, times), x(std::move(*x)), y(std::move(*y)), z(std::move(*z)) {}
}
