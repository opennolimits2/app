#include "engine/collada/translation_animation_channel.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
TranslationAnimationChannel::TranslationAnimationChannel(std::string const* name, std::int32_t component,
                                                         std::vector<double>* times, std::vector<double>* values)
    : AnimationChannel(name, times), component(component), values(std::move(*values)) {}
}
