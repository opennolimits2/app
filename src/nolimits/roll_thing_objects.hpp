#pragma once

#include "engine/moving_object.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/car.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {

struct RCSound;

inline engine::MovingObject* child_at(engine::GameObject* object, std::size_t index) {
    return static_cast<engine::MovingObject*>(object)->children[index].get();
}

inline std::uint32_t child_count(engine::GameObject* object, bool& any) {
    auto const& children = static_cast<engine::MovingObject*>(object)->children;
    auto const count = static_cast<std::uint32_t>(children.size());
    any = static_cast<std::int32_t>(count) >= 1;
    return count;
}

bool collect_wheel_animation(std::vector<WheelAnimation>* wheels, engine::GameObject* object);

}
