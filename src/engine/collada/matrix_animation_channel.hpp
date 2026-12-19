#pragma once

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct MatrixAnimationChannel : AnimationChannel {
    std::vector<Matrix4x4<double>> values;

    MatrixAnimationChannel(std::string const* name, std::vector<double>* times, std::vector<Matrix4x4<double>>* values);
    void apply(Transform* transform, double time) const override;
};
}
