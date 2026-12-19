#pragma once

#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/various_types.hpp"

#include <cstdint>

namespace nolimits {
struct NLPickMemento;

struct SceneObjectInstanceArguments {
    std::int32_t reserved_value = 0;
    engine::Vector3<float> position;

    SceneObjectInstanceArguments() = default;
    explicit SceneObjectInstanceArguments(NLPickMemento const* memento);
};
}
