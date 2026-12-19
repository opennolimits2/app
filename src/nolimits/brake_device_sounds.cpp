#include "nolimits/arrow_friction_brake_device.hpp"

#include "engine/file_path.hpp"
#include "nolimits/band_m_friction_brake_device.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/friction_brake_device.hpp"
#include "nolimits/main.hpp"
#include "nolimits/moveable_magnetic_brake_device.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/schwarzkopf_friction_brake_device.hpp"
#include "nolimits/woody_brake_device.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

namespace {

constexpr RCSoundOption plain_sound_options = {};
constexpr float MECHANISM_SOUND_VOLUME = 0.7f;
constexpr float MECHANISM_SOUND_REFERENCE_DISTANCE = 3.0f;
constexpr float MECHANISM_SOUND_MAXIMUM_DISTANCE = 8.0f;

std::shared_ptr<RCSound> load_brake_sound(engine::JobState* job, char const* path_text, float volume, float reference_distance,
                                            float maximum_distance) {
    engine::FilePath const path(path_text);
    RCSoundOption const options = plain_sound_options;
    return RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, volume, reference_distance, maximum_distance);
}

}

std::shared_ptr<RCSound> FrictionBrakeDevice::create_friction_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/brakes.wav", 0.88f, 9.0f, 20.0f);
}

std::shared_ptr<RCSound> FrictionBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/brake_close.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> FrictionBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/pneumatic.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> BandMFrictionBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/BMbrake_close.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> BandMFrictionBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/BMbrake_open.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> ArrowFrictionBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/arrow_brake_close.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> ArrowFrictionBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/arrow_brake_open.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            5.8f);
}

std::shared_ptr<RCSound> SchwarzkopfFrictionBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/SchwarzkopfBrake_close.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> SchwarzkopfFrictionBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/SchwarzkopfBrake_open.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            MECHANISM_SOUND_MAXIMUM_DISTANCE);
}

std::shared_ptr<RCSound> WoodyBrakeDevice::create_friction_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/woodybrk.wav", 0.85f, 8.0f,
                            10.0f);
}

std::shared_ptr<RCSound> WoodyBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/WoodenBrake2_close.wav", MECHANISM_SOUND_VOLUME, 2.0f,
                            5.5f);
}

std::shared_ptr<RCSound> WoodyBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/WoodenBrake2_open.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            5.0f);
}

std::shared_ptr<RCSound> MoveableMagneticBrakeDevice::create_closing_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/mag_brake_close.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            17.0f);
}

std::shared_ptr<RCSound> MoveableMagneticBrakeDevice::create_opening_sound(engine::JobState* job) {
    return load_brake_sound(job, "base:data/sounds/coaster/mag_brake_open.wav", MECHANISM_SOUND_VOLUME, MECHANISM_SOUND_REFERENCE_DISTANCE,
                            5.0f);
}

}
