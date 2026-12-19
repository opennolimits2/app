#pragma once

#include "nolimits/switchable_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/rc_sound.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {

struct SectionSettings;
struct TrainOnSection;

struct BrakeDevice : SwitchableDevice {
    SoundReference friction_sound;
    SoundReference closing_sound;
    SoundReference opening_sound;
    float animation_time = 0;
    bool friction_sound_playing = false;
    bool friction_sound_updated = false;
    bool animating = false;
    bool animation_pending = false;

    explicit BrakeDevice(DeviceSlot new_slot);
    ~BrakeDevice() override;

    void set_sound_positions(std::size_t count, engine::Vector3<float> const* positions) override;
    void update(float time_step) override;
    void update_scene_objects() override;
    void animate(bool immediately);
    void start(engine::JobState* job, DevicePositions const& positions, bool new_active);
    void release_sounds() override;
    void set_active(bool new_active) override;
    void update_friction_sound(double speed);
    void open_brake();
    void close_brake();
    void trim_brake(SectionSettings const& settings, double speed);
    void trim_brake_behind_position(SectionSettings const& settings, TrainOnSection const* overlapping, bool behind_brake_position);

    virtual std::shared_ptr<RCSound> create_friction_sound(engine::JobState* job);
    virtual std::shared_ptr<RCSound> create_closing_sound(engine::JobState* job);
    virtual std::shared_ptr<RCSound> create_opening_sound(engine::JobState* job);
};

}
