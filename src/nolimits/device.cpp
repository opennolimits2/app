#include "nolimits/device.hpp"

#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/play_session.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

namespace nolimits {
void Device::set_sound_positions(std::size_t, engine::Vector3<float> const*) {}

void Device::release_sounds() {}

void Device::update(float) {}

void Device::update_scene_objects() {}

void Device::create_scene_objects(engine::JobState*) {}

namespace {
constexpr double SMALLEST_NOMINAL_SPEED = 0x1p-22;

}

void Device::restart_sound(SoundReference const& reference) {
    reference.stop_immediately();
    if (Device::coasters_started()) {
        reference.start_immediately();
    }
}

namespace {

float clamp_pitch(float pitch) {
    return pitch > 0.1f ? std::fmin(pitch, 10.0f) : 0.1f;
}

double creep_speed(double target) {
    auto half = target * 0.5;
    if (std::fabs(half) < 0.2) {
        return 0;
    }
    return half > -0.4 ? std::fmin(half, 0.4) : -0.4;
}
}

void ChainDevice::update(float time_step) {
    auto target = 0.0;
    if (direction == DeviceDirection::backward) {
        target = -nominal_speed;
    } else if (direction == DeviceDirection::forward) {
        target = nominal_speed;
    }
    if (creep) {
        target = creep_speed(target);
    }
    auto previous = running_speed;
    auto step = static_cast<double>(time_step);
    auto current = previous;
    if (previous != target) {
        if (previous > target) {
            current = previous - step * nominal_deceleration;
            running_speed = current;
            if (current < target) {
                running_speed = target;
                current = target;
            }
        } else {
            current = step * nominal_acceleration + previous;
            running_speed = current;
            if (current > target) {
                running_speed = target;
                current = target;
            }
        }
        if (nominal_speed >= SMALLEST_NOMINAL_SPEED && sound.sound != nullptr) {
            auto ratio = static_cast<float>(std::fabs(current) / nominal_speed);
            auto pitch = (1.0f - ratio) * 0.5f + ratio;
            sound.sound->set_pitch(clamp_pitch(pitch));
            sound.sound->set_volume(ratio * 0.4f);
        }
    }
    auto average = (previous + current) * 0.5;
    if (average != 0) {
        travel = average * step + travel;
    }
}

void LiftDevice::update(float) {
    drive->configure(nominal_speed, nominal_acceleration, nominal_deceleration);
    auto speed = drive->speed();
    auto previous = drive_speed;
    if (speed == previous) {
        return;
    }
    if (nominal_speed >= SMALLEST_NOMINAL_SPEED) {
        auto ratio = static_cast<float>(std::fabs(speed) / nominal_speed);
        auto level = ratio > 0 ? std::fmin(ratio, 1.0f) : 0.0f;
        auto* primary = primary_sound.sound.get();
        auto* secondary = secondary_sound.sound.get();
        if (primary != nullptr) {
            primary->set_pitch(clamp_pitch(level));
        }
        if (secondary != nullptr) {
            secondary->set_pitch(clamp_pitch(level * 0.942f));
        }
        auto volume = level * level;
        if (primary != nullptr) {
            primary->set_volume(volume);
        }
        if (secondary != nullptr) {
            secondary->set_volume(volume);
        }
    }
    if (speed == 0) {
        if (primary_sound.sound != nullptr) {
            primary_sound.sound->stop_immediately();
        }
        if (secondary_sound.sound != nullptr) {
            secondary_sound.sound->stop_immediately();
        }
    } else if (previous == 0) {
        if (primary_sound.sound != nullptr) {
            primary_sound.sound->play(0);
        }
        if (secondary_sound.sound != nullptr) {
            secondary_sound.sound->play(0);
        }
    }
    drive_speed = speed;
}

double longest_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& scene_objects) {
    double longest_time = 0;
    for (auto const& scene_object : scene_objects) {
        auto* const model = static_cast<engine::Model const*>(static_cast<engine::MovingObject*>(scene_object.get())->model.get());
        if (model == nullptr) {
            continue;
        }
        double minimum;
        double maximum;
        if (!model->time_range(&minimum, &maximum)) {
            continue;
        }
        if (maximum > longest_time) {
            longest_time = maximum;
        }
    }
    return longest_time;
}

void Device::add_scene_object(engine::GameObject* object) {
    scene_objects.push_back(engine::IntrusivePointer<engine::GameObject>::retained(object));
}

Device::~Device() = default;

void Device::release_scene_objects() {
    scene_objects.clear();
}

void apply_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& objects, double time) {
    for (auto const& object : objects) {
        static_cast<engine::MovingObject*>(object.get())->set_animation_time(time);
        object->update_hierarchy(true, false, 0);
    }
}

bool& Device::coasters_started() {
    static bool started = true;
    return started;
}

}
