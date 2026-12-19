#pragma once

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"

#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct MatrixComponentAnimationChannel : AnimationChannel {
    std::vector<double> values;
    std::int32_t row;
    std::int32_t column;

    MatrixComponentAnimationChannel(std::string const* name, std::int32_t row, std::int32_t column, std::vector<double>* times,
                                    std::vector<double>* values);
    void apply(Transform* transform, double time) const override;
};
}
