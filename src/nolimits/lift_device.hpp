#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/vector.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/car.hpp"
#include "nolimits/device.hpp"
#include "nolimits/section.hpp"
#include "nolimits/sound_reference.hpp"

#include <memory>

namespace nolimits {
struct LiftDevice : BwdOffFwdSwitchableDevice {
    double nominal_speed = 0;
    double nominal_acceleration = 0;
    double nominal_deceleration = 0;
    double drive_speed = 0;
    std::shared_ptr<BwdOffFwdSwitchableDevice> drive;
    SoundReference primary_sound;
    SoundReference secondary_sound;
    LiftMotorSoundType motor_sound_type = LiftMotorSoundType::none;
    bool motor_at_end = false;
    bool disengaged = false;
    bool train_reversed = false;
    bool has_secondary_sound = false;

    LiftDevice(LiftMotorSoundType new_motor_sound_type, bool new_motor_at_end, std::shared_ptr<BwdOffFwdSwitchableDevice> new_drive);
    ~LiftDevice() override;

    void start(engine::JobState* job, engine::Vector3<float> const& position, DevicePositions const& positions, double speed, double acceleration,
               double deceleration);
    void update(float time_step) override;
    void set_direction(DeviceDirection new_direction) override;
    void configure(double speed, double acceleration, double deceleration) override;
    double speed() const override;
    void set_creep(bool creep) override;
    bool supports_creep() const override;
    void release_sounds() override;
    void creep_forward();

private:
    static float lift_sound_volume(double nominal_speed);
};
}
