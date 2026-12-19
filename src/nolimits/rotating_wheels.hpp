#pragma once

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "nolimits/car.hpp"
#include "nolimits/rc_sound.hpp"

#include <vector>

namespace nolimits {
struct RotatingWheels {
    std::vector<WheelAnimation> wheels;

    void rotate(float distance);
    void clear();
    void add_scene_object(engine::GameObject* object);
};
}
