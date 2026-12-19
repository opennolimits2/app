#include "engine/collada/rotation_animation_channel.hpp"

#include "engine/collada/animation_channel.hpp"
#include "engine/collada/scene_conversion.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace engine::collada {
namespace {
constexpr double ANGLE_JUMP_LIMIT = 45.0;

constexpr double INSERTED_ANGLE_COUNT_LIMIT = 1000000.0;
}

void RotationAnimationChannel::insert_wrapped_angles() {
    auto& angles = values;
    auto& times = this->times;
    if (angles.empty()) {
        return;
    }
    if (times.size() != angles.size()) {
        return;
    }
    if (times.size() < 2) {
        return;
    }
    auto current_angle = angles[0];
    auto current_time = times[0];
    for (std::size_t index = 1; index < angles.size(); ++index) {
        auto const previous_angle = current_angle;
        auto const previous_time = current_time;
        current_angle = angles[index];
        current_time = times[index];
        auto const jump = std::fabs(current_angle - previous_angle);
        if (!(jump > ANGLE_JUMP_LIMIT)) {
            continue;
        }
        auto const floored = std::floor(jump / ANGLE_JUMP_LIMIT);
        double limited = INSERTED_ANGLE_COUNT_LIMIT;
        if (!(floored > INSERTED_ANGLE_COUNT_LIMIT)) {
            limited = !(floored < 0.0) ? floored : 0.0;
        }
        auto const count = static_cast<std::int32_t>(limited);
        if (count < 1) {
            continue;
        }
        auto const angle_difference = current_angle - previous_angle;
        auto const time_difference = current_time - previous_time;
        auto const denominator = static_cast<double>(count + 1);
        for (std::int32_t inserted = 0; inserted != count; ++inserted) {
            auto const fraction = static_cast<double>(inserted + 1) / denominator;
            auto const angle = fraction * angle_difference + previous_angle;
            auto const time = fraction * time_difference + previous_time;
            auto const position = index + static_cast<std::size_t>(inserted);
            angles.insert(angles.begin() + static_cast<std::ptrdiff_t>(position), angle);
            times.insert(times.begin() + static_cast<std::ptrdiff_t>(position), time);
        }
        index += static_cast<std::size_t>(count);
    }
}

RotationAnimationChannel::RotationAnimationChannel(std::string const* name, std::int32_t component, std::vector<double>* times,
                                                   std::vector<double>* values)
    : AnimationChannel(name, times), component(component), values(std::move(*values)) {
    if (component != 3) {
        return;
    }
    insert_wrapped_angles();
}
}
