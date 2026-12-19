#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/car.hpp"
#include "nolimits/device.hpp"
#include "nolimits/rotating_wheels.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/track_slot_build.hpp"

#include <cstddef>

namespace nolimits {
struct TransportDevice : BwdOffFwdSwitchableDevice {
    double nominal_speed = 0;
    double nominal_acceleration = 0;
    double nominal_deceleration = 0;
    SoundReference running_sound;
    SoundReference start_sound;
    SoundReference stop_sound;
    RotatingWheels rotating_wheels;
    TransportShape slot_kind = TransportShape::none;
    double wheel_speed = 0;
    double wheel_travel = 0;

    TransportDevice(DeviceSlot new_slot, TransportShape new_slot_kind);
    ~TransportDevice() override;

    void start(engine::JobState* job, DevicePositions const& positions, double speed, double acceleration, double deceleration);
    void set_sound_positions(std::size_t count, engine::Vector3<float> const* positions) override;
    void update(float time_step) override;
    void set_direction(DeviceDirection new_direction) override;
    void update_train_sound(double speed) const;
    double directed_speed() const;
    bool is_linear_motor() const;
    void configure(double speed, double acceleration, double deceleration) override;
    double speed() const override;
    void set_creep(bool creep) override;
    bool supports_creep() const override;
    void update_scene_objects() override;
    void release_sounds() override;
    void stop();
};
}
