#pragma once

#include "engine/entity.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"

namespace nolimits {
struct ChainDevice : BwdOffFwdSwitchableDevice {
    double nominal_speed = 0;
    double nominal_acceleration = 0;
    double nominal_deceleration = 0;
    double running_speed = 0;
    double travel = 0;
    SoundReference sound;
    engine::IntrusivePointer<engine::Entity> render_chain;
    bool creep = false;

    ChainDevice();
    ~ChainDevice() override;

    void start(engine::JobState* job, DevicePositions const& positions, double speed, double acceleration, double deceleration, bool lift_switch);
    void release_scene_objects() override;
    void update(float time_step) override;
    void update_scene_objects() override;
    void advance_render_chain(double distance) const;
    void set_direction(DeviceDirection new_direction) override;
    void configure(double speed, double acceleration, double deceleration) override;
    double speed() const override;
    void set_creep(bool new_creep) override;
    bool supports_creep() const override;
    void release_sounds() override;
    void set_render_chain(engine::Entity* entity);
};
}
