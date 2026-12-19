#pragma once

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/back_balanced_car.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/scenic_railroad_chuff_cycle.hpp"
#include "nolimits/sound_reference.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
struct BackBalancedCar;

struct ScenicRailroadLocoCar : BackBalancedCar {
    ScenicRailroadLocoCar(std::int32_t index, double new_rate);
    ~ScenicRailroadLocoCar() override;
    void update_object_frames() override;
    void update_animations() override;
    void reset(void* context) override;
    void update(float time_step) override;
    void update_steam_sound(double train_speed);
    void restart_engine_sound();

    double phase;
    double rate;
    std::array<double, 13> channel_scales;
    std::array<double, 13> channel_values;
    std::array<std::vector<engine::IntrusivePointer<engine::GameObject>>, 13> channel_objects;
    SoundReference first_engine_sound;
    SoundReference second_engine_sound;
    SoundReference steam_idle_loop_sound;
    SoundReference third_engine_sound;
    SoundReference steam_loco_loop_sound;
    ScenicRailroadChuffCycle chuff_cycle;
    bool unlashed;
    bool first_timer_active;
    bool moving;
    double elapsed;
    float smoothed_volume;
    bool last_unlashed;
    double speed;
    float smoothed_pitch;
    std::int32_t sound_toggle;
    float first_timer;
    float second_timer;
    bool station_sound_playing;
    bool steam_loco_loop_playing;
    LocoState state;
    void animate_channel(std::size_t index, double value, double scaled);
};
}
