#pragma once

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct ScaleXYZAnimationChannel : AnimationChannel {
    std::vector<double> x;
    std::vector<double> y;
    std::vector<double> z;

    ScaleXYZAnimationChannel(std::string const* name, std::vector<double>* times, std::vector<double>* x, std::vector<double>* y,
                             std::vector<double>* z);
    void apply(Transform* transform, double time) const override;
};
}
