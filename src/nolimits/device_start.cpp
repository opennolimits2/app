#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/chain_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/lift_device.hpp"
#include "nolimits/main.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/rotating_wheels.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/station_gates_device.hpp"
#include "nolimits/station_platform_device.hpp"
#include "nolimits/station_seat_locker_device.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/transport_device.hpp"

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
namespace {
constexpr RCSoundOption plain_sound_options = {};
constexpr RCSoundOption extension_search_options = RCSoundOption::search_extension;
constexpr float NEAR_SOUND_RADIUS = 3.0f;
constexpr float PATH_SOUND_RADIUS = 0.0f;
constexpr float STATION_SOUND_VOLUME = 0.65f;
constexpr float STATION_SOUND_REFERENCE_DISTANCE = 2.0f;
constexpr float STATION_SOUND_MAXIMUM_DISTANCE = 5.0f;
constexpr float TRANSPORT_MOTOR_SOUND_VOLUME = 0.7f;
constexpr float TRANSPORT_MOTOR_SOUND_REFERENCE_DISTANCE = 1.5f;
constexpr float TRANSPORT_MOTOR_SOUND_MAXIMUM_DISTANCE = 4.0f;

}

void SoundReference::place_on_positions(float radius, std::vector<engine::Vector3<float>> const& positions) const {
    if (sound == nullptr) {
        return;
    }
    sound->store_positions(radius, positions.size(), positions.data());
    auto* const placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    if (placed->environment_mode == EnvironmentMode::zoned) {
        return;
    }
    placed->environment_mode = EnvironmentMode::zoned;
    placed->mark_changed(SoundChange::environment_mode);
}

void SoundReference::place_at_position(engine::Vector3<float> const& position) const {
    auto* placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    placed->set_start_position_locked(false);
    placed = sound.get();
    if (placed == nullptr) {
        return;
    }
    if (position.x != placed->position.x || position.y != placed->position.y || position.z != placed->position.z) {
        placed->position = position;
        placed->mark_changed(SoundChange::positions);
        placed = sound.get();
        if (placed == nullptr) {
            return;
        }
    }
    if (placed->environment_mode == EnvironmentMode::zoned) {
        return;
    }
    placed->environment_mode = EnvironmentMode::zoned;
    placed->mark_changed(SoundChange::environment_mode);
}

void SoundReference::load_path_sound(engine::JobState* job, engine::FilePath const& path, float volume, float reference_distance, float maximum_distance,
                                     std::vector<engine::Vector3<float>> const& positions) {
    RCSoundOption const options = extension_search_options;
    install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, volume, reference_distance, maximum_distance));
    place_on_positions(PATH_SOUND_RADIUS, positions);
}

namespace {

void apply_scene_object_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& scene_objects, double time) {
    if (scene_objects.empty()) {
        return;
    }
    apply_animation_time(scene_objects, time);
}

}

void BrakeDevice::start(engine::JobState* job, DevicePositions const& positions, bool new_active) {
    if (slot != DeviceSlot::none) {
        friction_sound.install(create_friction_sound(job));
        friction_sound.place_on_positions(NEAR_SOUND_RADIUS, positions);
        closing_sound.install(create_closing_sound(job));
        closing_sound.place_on_positions(NEAR_SOUND_RADIUS, positions);
        opening_sound.install(create_opening_sound(job));
        opening_sound.place_on_positions(NEAR_SOUND_RADIUS, positions);
    }
    friction_sound_playing = false;
    friction_sound_updated = false;
    active = new_active;
    create_scene_objects(job);
    animate(true);
}

void ChainDevice::start(engine::JobState* job, DevicePositions const& positions, double speed, double acceleration, double deceleration,
                          bool lift_switch) {
    direction = DeviceDirection::off;
    create_scene_objects(job);
    creep = false;
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
    running_speed = 0;
    travel = 0;
    if (lift_switch) {
        return;
    }
    {
        engine::FilePath const path("base:data/sounds/coaster/BMQuietLift.wav");
        RCSoundOption const options = extension_search_options;
        sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.4f,
                                                                                1.3f, 3.0f));
    }
    sound.place_on_positions(PATH_SOUND_RADIUS, positions);
}

void TransportDevice::start(engine::JobState* job, DevicePositions const& positions, double speed, double acceleration, double deceleration) {
    direction = DeviceDirection::off;
    create_scene_objects(job);
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
    wheel_speed = 0;
    wheel_travel = 0;
    rotating_wheels.clear();
    if (slot_kind != TransportShape::friction_tire || nominal_acceleration == 0.0) {
        return;
    }
    if (!positions.empty()) {
        {
            engine::FilePath const path("base:data/sounds/coaster/newwheel_loop_with_high_pitch_sound.wav");
            RCSoundOption const options = plain_sound_options;
            running_sound.install(RCSoundLayer::instance()->load_ambient_sound_with_maximum_distance(
                                             job, &path, &options, 0.25f,
                                             6.0f, 10.0f));
        }
        running_sound.place_on_positions(PATH_SOUND_RADIUS, positions);
    }
    if (!positions.empty()) {
        {
            engine::FilePath const path("base:data/sounds/coaster/Electric Motor Start_mono_norm");
            RCSoundOption const options = extension_search_options;
            start_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(
                                           job, &path, &options, TRANSPORT_MOTOR_SOUND_VOLUME,
                                           TRANSPORT_MOTOR_SOUND_REFERENCE_DISTANCE, TRANSPORT_MOTOR_SOUND_MAXIMUM_DISTANCE));
        }
        start_sound.place_on_positions(PATH_SOUND_RADIUS, positions);
    }
    if (!positions.empty()) {
        {
            engine::FilePath const path("base:data/sounds/coaster/Electric Motor Stop_mono_norm");
            RCSoundOption const options = extension_search_options;
            stop_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(
                                          job, &path, &options, TRANSPORT_MOTOR_SOUND_VOLUME,
                                          TRANSPORT_MOTOR_SOUND_REFERENCE_DISTANCE, TRANSPORT_MOTOR_SOUND_MAXIMUM_DISTANCE));
        }
        stop_sound.place_on_positions(PATH_SOUND_RADIUS, positions);
    }
    for (auto const& scene_object : scene_objects) {
        rotating_wheels.add_scene_object(scene_object.get());
    }
}

void LiftDevice::start(engine::JobState* job, engine::Vector3<float> const& position, DevicePositions const& positions, double speed,
                         double acceleration, double deceleration) {
    direction = DeviceDirection::off;
    create_scene_objects(job);
    nominal_speed = std::fabs(speed);
    nominal_acceleration = std::fabs(acceleration);
    nominal_deceleration = std::fabs(deceleration);
    disengaged = false;
    has_secondary_sound = false;
    drive_speed = 0;
    drive->set_creep(false);
    drive->configure(nominal_speed, nominal_acceleration, nominal_deceleration);
    primary_sound.reset();
    secondary_sound.reset();
    if (motor_sound_type != LiftMotorSoundType::none) {
        if (motor_sound_type == LiftMotorSoundType::thriller_and_olympia) {
            {
                engine::FilePath const path("base:data/sounds/coaster/thriller_lift4.flac");
                RCSoundOption const options = plain_sound_options;
                primary_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options,
                                                                                                lift_sound_volume(nominal_speed), 3.0f,
                                                                                                4.5f));
            }
            primary_sound.place_at_position(position);
            {
                engine::FilePath const path("base:data/sounds/coaster/olympia_lift2.flac");
                RCSoundOption const options = plain_sound_options;
                secondary_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options,
                                                                                                  lift_sound_volume(nominal_speed), 1.5f,
                                                                                                  3.0f));
            }
            if (secondary_sound.sound != nullptr) {
                secondary_sound.sound->set_start_position_locked(false);
                if (secondary_sound.sound != nullptr) {
                    secondary_sound.sound->store_positions(PATH_SOUND_RADIUS, positions.size(), positions.data());
                    auto* const sound = secondary_sound.sound.get();
                    if (sound != nullptr && sound->environment_mode != EnvironmentMode::zoned) {
                        sound->environment_mode = EnvironmentMode::zoned;
                        sound->mark_changed(SoundChange::environment_mode);
                    }
                }
            }
        } else {
            {
                engine::FilePath const path("base:data/sounds/coaster/motor2_reduced_mono.wav");
                RCSoundOption const options = plain_sound_options;
                primary_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options,
                                                                                                lift_sound_volume(nominal_speed), 2.0f,
                                                                                                5.0f));
            }
            primary_sound.place_at_position(position);
        }
    }
    if (secondary_sound.sound != nullptr) {
        has_secondary_sound = true;
    }
}

void StationPlatformDevice::start(engine::JobState* job, DevicePositions const& positions, bool has_train) {
    motion = DeviceMotion::idle;
    moved = false;
    rate = 0;
    position = 0;
    travel = 0;
    auto const longest_time = longest_animation_time(scene_objects);
    travel = longest_time;
    rate = longest_time > 0 ? 1.0 / longest_time : 1.0;
    position = has_train ? 1.0 : 0.0;
    if (!lower_platform_object.text.empty()) {
        decreasing_sound.load_path_sound(job, lower_platform_object, lower_platform_offset, STATION_SOUND_REFERENCE_DISTANCE,
                        STATION_SOUND_MAXIMUM_DISTANCE, positions);
    }
    if (!raise_platform_object.text.empty()) {
        increasing_sound.load_path_sound(job, raise_platform_object, raise_platform_offset, STATION_SOUND_REFERENCE_DISTANCE,
                        STATION_SOUND_MAXIMUM_DISTANCE, positions);
    }
    apply_scene_object_animation_time(scene_objects, (1.0 - position) * travel);
}

void StationSeatLockerDevice::start(engine::JobState* job, DevicePositions const& positions, bool without_train) {
    motion = DeviceMotion::idle;
    moved = false;
    auto const longest_time = longest_animation_time(scene_objects);
    duration = longest_time;
    time = without_train ? 0.0 : longest_time;
    if (!raised_seats_object.text.empty()) {
        decreasing_sound.load_path_sound(job, raised_seats_object, STATION_SOUND_VOLUME, STATION_SOUND_REFERENCE_DISTANCE,
                        STATION_SOUND_MAXIMUM_DISTANCE, positions);
    }
    if (!lowered_seats_object.text.empty()) {
        increasing_sound.load_path_sound(job, lowered_seats_object, STATION_SOUND_VOLUME, STATION_SOUND_REFERENCE_DISTANCE,
                        STATION_SOUND_MAXIMUM_DISTANCE, positions);
    }
    apply_scene_object_animation_time(scene_objects, time);
}

void StationGatesDevice::start(engine::JobState* job, DevicePositions const& positions, bool closed) {
    operating_time = 2.0;
    rate = 0.5;
    opening = false;
    closing = false;
    moved = false;
    position = 0;
    travel = 0;
    travel = longest_animation_time(scene_objects);
    position = static_cast<double>(static_cast<std::uint32_t>(!closed));
    sound.reset();
    if (plays_sound) {
        {
            engine::FilePath const path("base:data/stations/standard/Gates.wav");
            RCSoundOption const options = extension_search_options;
            sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, STATION_SOUND_VOLUME,
                                                                                    STATION_SOUND_REFERENCE_DISTANCE, STATION_SOUND_MAXIMUM_DISTANCE));
        }
        sound.place_on_positions(NEAR_SOUND_RADIUS, positions);
    }
    apply_scene_object_animation_time(scene_objects, position * travel);
}
}
