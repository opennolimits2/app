#pragma once

#include "engine/collada/document.hpp"
#include "engine/matrix4x4.hpp"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace engine::collada {
struct AnimationChannel {
    std::vector<double> times;
    std::string name;

    AnimationChannel(std::string const* name, std::vector<double>* times);
    virtual ~AnimationChannel() = default;
    virtual void apply(Transform* transform, double time) const = 0;
    char const* time_line_problem() const;
};
}
