#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "nolimits/averager.hpp"
#include "nolimits/harness_sound.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rolling_sound_type.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "engine/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct JobState;
struct Texture;

}

namespace nolimits {

enum class AntirollBackSound;

struct BlockNode;
struct Gear;
struct Car;
struct BlockNode;
struct NLCoaster;
struct RollThing;
struct NLTrackTrigger;
struct CoasterStyle;
struct TrainSlot;
struct TrainShape;

enum class HarnessMotion {
    idle,
    closing,
    opening,
};

enum class FlyerMotion {
    idle,
    tilting,
    untilting,
};

enum class TrainControl {
    lash_to_track,
    unlash_from_track,
    control_target_speed,
    release_target_speed,
    open_harness,
    close_harness,
    tilt_flyer,
    untilt_flyer,
    set_target_speed,
    lock_spin,
    unlock_spin,
    lock_swing,
    unlock_swing,
    randomize_passengers,
};

float millibels_to_gain(std::int32_t millibels);

struct SoundReferenceGroup {
    std::vector<SoundReference> sounds;
    std::int32_t next_sound_index = 0;
};

struct NLTrain {
    NLTrackPos leading_end;
    NLTrackPos trailing_end;
    NLTrackPos position;
    NLTrackPos next_position;
    TrackRanges occupied_ranges;
    TrackRanges swept_ranges;
    TrackRanges span_ranges;
    NLCoaster* owner_coaster = nullptr;
    std::vector<std::shared_ptr<Gear>> gears;
    std::vector<std::shared_ptr<Car>> cars;
    std::array<std::shared_ptr<engine::Texture>, 4> wheel_textures;
    BlockNode* block_node = nullptr;
    std::shared_ptr<CoasterStyle const> coaster_style;
    double length = 0;
    double half_length = 0;
    double occupancy_length = 0;
    double inverse_occupancy_length = 0;
    double front_length = 0;
    double rear_length = 0;
    double target_speed = 0;
    double velocity = 0;
    double speed = 0;
    double acceleration = 0;
    double step_distance = 0;
    double standstill_time = 0;
    double device_acceleration = 0;
    double device_deceleration = 0;
    double minimum_speed = 0;
    double maximum_speed = 0;
    float minimum_speed_priority = 0;
    float maximum_speed_priority = 0;
    float flyer_position = 1.0f;
    float harness_position = 0;
    float wheel_travel = 0;
    SoundReference harness_closing_sound;
    SoundReference harness_opening_sound;
    engine::IntrusivePointer<StreamedSoundWrapper> onboard_streamed_sound;
    SoundReference flyer_tilting_sound;
    SoundReference flyer_untilting_sound;
    SoundReference rolling_sound;
    SoundReference onboard_rolling_sound;
    SoundReference wind_sound;
    SoundReference onboard_wind_sound;
    SoundReference anti_rollback_sound;
    SoundReference braking_sound;
    Averager<double, 10> deceleration_average;
    std::vector<SoundReferenceGroup> sound_groups;
    std::int32_t bogie_count = 0;
    engine::LinearCongruentialRandom48 sound_group_random = {.state = static_cast<std::uint32_t>(engine::random_generator()->next_bits())};
    std::uint8_t last_sound_group_index = 0;
    HarnessSound harness_sound = HarnessSound::style;
    bool anti_rollback_sound_playing = false;
    bool anti_rollback_clicking = false;
    bool braking_sound_playing = false;
    bool onboard = false;
    bool reversed = false;
    bool removed_from_track = false;
    std::uint8_t index = 0xff;
    std::uint8_t wheel_texture_level = 0;
    bool minimum_speed_active = false;
    bool maximum_speed_active = false;
    bool on_track = false;
    bool collided = false;
    bool lashed_to_track = true;
    bool target_speed_active = false;
    FlyerMotion flyer_motion = FlyerMotion::idle;
    HarnessMotion harness_motion = HarnessMotion::idle;

    explicit NLTrain(std::shared_ptr<CoasterStyle const> const& new_coaster_style);
    NLTrain(NLTrain const&) = delete;
    NLTrain& operator=(NLTrain const&) = delete;
    ~NLTrain();
    void reset_sounds();
    void release_sounds_and_scene_objects();
    void add_gear(std::shared_ptr<Gear> const& gear, double offset);
    std::int32_t add_car(std::shared_ptr<Car> const& car);
    void set_wheel_texture(std::uint32_t level, std::shared_ptr<engine::Texture> const& texture);
    bool at_standstill() const;
    double gravity_acceleration() const;
    double limited_velocity(double requested_velocity) const;
    bool stopped_by_impact();
    void load_wheel_textures(engine::JobState* job_state, std::array<engine::FilePath, 4> const& wheel_paths);
    bool has_car(std::int32_t car_index) const;
    Car const& car_at(std::int32_t car_index) const;
    bool has_bogie(std::int32_t bogie_index) const;
    void add_device_deceleration(double share, double deceleration);

private:
    static void place_sound(RCSound* sound, std::size_t index, engine::Vector3<float> const& position);
    static void tune_sound(RCSound* sound, float volume, float pitch);

public:
    double leading_length() const;
    double trailing_length() const;
    void limit_minimum_speed(double limit, float priority);
    void limit_maximum_speed(double limit, float priority);
    void update(float time_step);
    void control(TrainControl command, double value);
    void remove_from_track();
    void start(engine::JobState* job);
    void stop_running();
    void load_anti_rollback_sound(engine::JobState* job, AntirollBackSound sound_type, bool wooden_type, std::int32_t count);
    void set_onboard(bool new_onboard);
    void set_onboard_streamed_sound(StreamedSoundWrapper* wrapper);
    std::int32_t roll_thing_count() const;
    RollThing* roll_thing(std::int32_t index) const;
    Gear* bogie(std::int32_t index) const;
    std::int32_t view_point_roll_thing_count() const;
    RollThing* view_point_roll_thing(std::int32_t index) const;
    float squared_distance_to_bogies(engine::Vector3<float> const& point) const;
    void update_scene_objects(bool visible);
    void assign_block_node(BlockNode* node);
    void play_group_sound(NLTrackTrigger* trigger, std::int32_t gear_index, float volume, float pitch, float variation_weight);
    void update_animations();
    void apply_slot(TrainSlot const& slot);
    RollThing* roll_thing_at(std::int32_t index) const;
    Gear const& nth_bogie(std::int32_t index) const;
    void update_braking_sound();
    void update_anti_rollback_sound();
    void start_group_loading_scenic(engine::JobState* job);
    void start_group_loading_experimental(engine::JobState* job);
};

}
