#include "nolimits/brake_device.hpp"

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/main.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/section.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/train.hpp"

#include <cmath>
#include <cstddef>
#include <memory>
#include <vector>

namespace nolimits {

void BrakeDevice::set_sound_positions(std::size_t count, engine::Vector3<float> const* positions) {
    friction_sound.store_positions(3.0f, count, positions);
    closing_sound.store_positions(3.0f, count, positions);
    opening_sound.store_positions(3.0f, count, positions);
}

void BrakeDevice::update(float time_step) {
    if (animating) {
        animation_time += time_step;
        animation_pending = true;
    }
    if (!friction_sound_playing || friction_sound_updated) {
        friction_sound_updated = false;
        return;
    }
    friction_sound.stop_immediately();
    friction_sound_playing = false;
    friction_sound_updated = false;
}

void BrakeDevice::release_sounds() {
    closing_sound.reset();
    opening_sound.reset();
    friction_sound.reset();
}

void BrakeDevice::update_scene_objects() {
    if (!animation_pending) {
        return;
    }
    animation_pending = false;
    animate(false);
}

void BrakeDevice::set_active(bool new_active) {
    if (active == new_active) {
        return;
    }
    active = new_active;
    animating = true;
    animation_time = 0;
    if (new_active) {
        opening_sound.stop_immediately();
        if (Device::coasters_started()) {
            closing_sound.start_immediately();
        }
        return;
    }
    if (friction_sound_playing) {
        friction_sound.stop_immediately();
        friction_sound_playing = false;
    }
    closing_sound.stop_immediately();
    if (Device::coasters_started()) {
        opening_sound.start_immediately();
    }
}

void BrakeDevice::update_friction_sound(double speed) {
    if (!active || speed < 0.0001) {
        if (friction_sound_playing) {
            friction_sound.stop_immediately();
            friction_sound_playing = false;
        }
        friction_sound_updated = true;
        return;
    }
    if (!friction_sound_playing) {
        if (Device::coasters_started()) {
            friction_sound.start_immediately();
        }
        friction_sound_playing = true;
    }
    auto volume = speed * 0x1.99999ap-4;
    auto clamped_volume = volume > 0 ? std::fmin(volume, 1.0) : 0.0;
    if (friction_sound.sound != nullptr) {
        friction_sound.sound->set_volume(static_cast<float>(clamped_volume));
    }
    friction_sound_updated = true;
}

std::shared_ptr<RCSound> BrakeDevice::create_friction_sound(engine::JobState*) {
    return {};
}

std::shared_ptr<RCSound> BrakeDevice::create_closing_sound(engine::JobState*) {
    return {};
}

std::shared_ptr<RCSound> BrakeDevice::create_opening_sound(engine::JobState*) {
    return {};
}

BrakeDevice::BrakeDevice(DeviceSlot new_slot) : SwitchableDevice(new_slot) {}

BrakeDevice::~BrakeDevice() {
    closing_sound.reset();
    opening_sound.reset();
    friction_sound.reset();
}

namespace {
engine::Model const* scene_object_model(engine::GameObject* scene_object) {
    return static_cast<engine::Model const*>(static_cast<engine::MovingObject*>(scene_object)->model.get());
}

double half_animation_length(engine::Model const& model) {
    double minimum;
    double maximum = 0;
    if (!model.time_range(&minimum, &maximum)) {
        maximum = 0;
    }
    return maximum * 0.5;
}
}

void BrakeDevice::animate(bool immediately) {
    auto const* const first = scene_objects.data();
    auto const* const last = first + scene_objects.size();
    if (first == last) {
        animating = false;
        return;
    }
    auto const is_active = active;
    auto unfinished = false;
    for (auto const* iterator = first; iterator != last; ++iterator) {
        auto* const scene_object = iterator->get();
        auto const* const model = scene_object_model(scene_object);
        if (model == nullptr) {
            continue;
        }
        auto const half_length = half_animation_length(*model);
        double time;
        if (immediately) {
            time = is_active ? 0.0 : half_length;
        } else if (is_active) {
            auto const elapsed = half_length + static_cast<double>(animation_time);
            auto const before_end = !(elapsed >= half_length + half_length);
            unfinished = before_end || unfinished;
            time = before_end ? elapsed : 0.0;
        } else {
            auto const clock = static_cast<double>(animation_time);
            auto const clamped = !(half_length <= clock);
            unfinished = clamped || unfinished;
            time = clamped ? clock : half_length;
        }
        static_cast<engine::MovingObject*>(scene_object)->set_animation_time(time);
        scene_object->update_hierarchy(true, false, 0);
    }
    if (!immediately && unfinished) {
        return;
    }
    animating = false;
}

namespace {
constexpr double SMALLEST_TRIM_THRESHOLD = 0x1p-22;
}

void BrakeDevice::open_brake() {
    if (active) {
        set_active(false);
    }
}

void BrakeDevice::close_brake() {
    if (!active) {
        set_active(true);
    }
}

void BrakeDevice::trim_brake(SectionSettings const& settings, double speed) {
    if (active) {
        auto threshold = settings.trim_speed - settings.trim_speed_tolerance;
        threshold = threshold < SMALLEST_TRIM_THRESHOLD ? SMALLEST_TRIM_THRESHOLD : threshold;
        if (speed <= threshold) {
            set_active(false);
        }
        return;
    }
    if (speed >= settings.trim_speed + settings.trim_speed_tolerance) {
        set_active(true);
    }
}

void BrakeDevice::trim_brake_behind_position(SectionSettings const& settings, TrainOnSection const* overlapping, bool behind_brake_position) {
    if (overlapping == nullptr || !behind_brake_position) {
        open_brake();
        return;
    }
    trim_brake(settings, overlapping->train->speed);
}
}
