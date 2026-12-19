#include "nolimits/rotating_wheels.hpp"

#include "engine/moving_object.hpp"
#include "nolimits/car.hpp"
#include "nolimits/roll_thing_objects.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

void RotatingWheels::rotate(float distance) {
    for (auto& wheel : wheels) {
        auto const advanced = distance * wheel.rate + wheel.phase;
        wheel.phase = advanced - std::floor(advanced);
        set_animation_time(*wheel.object, static_cast<double>(wheel.phase));
    }
}

void RotatingWheels::add_scene_object(engine::GameObject* object) {
    collect_wheel_animation(&wheels, object);
    auto const& children = static_cast<engine::MovingObject*>(object)->children;
    for (auto const& child : children) {
        add_scene_object(child.get());
    }
}

void RotatingWheels::clear() {
    wheels.clear();
}
}
