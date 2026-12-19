#include "engine/moving_object.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {

bool set_animation_time(engine::GameObject& object, double time) {
    return static_cast<engine::MovingObject&>(object).set_animation_time(time);
}

}
