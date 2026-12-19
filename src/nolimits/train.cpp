#include "nolimits/train.hpp"

#include "engine/allege.hpp"
#include "engine/file_path.hpp"
#include "engine/intersection.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/config.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/section.hpp"
#include "nolimits/sound_reference.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"
#include "nolimits/train_slot.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
using DecelerationAverage = Averager<double, 10>;

void NLTrain::set_wheel_texture(std::uint32_t level, std::shared_ptr<engine::Texture> const& texture) {
    if (level > 3) {
        return;
    }
    wheel_textures[level] = texture;
    if (level == 0) {
        wheel_texture_level = 0;
    }
}

double NLTrain::leading_length() const {
    if (reversed) {
        return rear_length;
    }
    return front_length;
}

double NLTrain::trailing_length() const {
    if (reversed) {
        return front_length;
    }
    return rear_length;
}

void NLTrain::limit_minimum_speed(double limit, float priority) {
    if (!minimum_speed_active) {
        minimum_speed_active = true;
        minimum_speed = limit;
        minimum_speed_priority = priority;
        return;
    }
    if (!(minimum_speed <= limit)) {
        return;
    }
    minimum_speed = limit;
    minimum_speed_priority = std::max(minimum_speed_priority, priority);
}

void NLTrain::limit_maximum_speed(double limit, float priority) {
    if (!maximum_speed_active) {
        maximum_speed_active = true;
        maximum_speed = limit;
        maximum_speed_priority = priority;
        return;
    }
    if (!(maximum_speed >= limit)) {
        return;
    }
    maximum_speed = limit;
    maximum_speed_priority = std::max(maximum_speed_priority, priority);
}

void NLTrain::update(float time_step) {
    if (harness_motion != HarnessMotion::idle) {
        auto const hydraulic = harness_sound == HarnessSound::hydraulic;
        if (harness_motion == HarnessMotion::opening) {
            auto const opening_rate = hydraulic ? 1.0f / 1.97f : 0.6f;
            harness_position = opening_rate * time_step + harness_position;
            if (harness_position >= 1) {
                harness_position = 1;
                harness_motion = HarnessMotion::idle;
            }
        } else {
            auto const closing_rate = hydraulic ? 1.0f / 1.6f : 1.0f / 1.1111f;
            harness_position = harness_position - closing_rate * time_step;
            if (harness_position <= 0) {
                harness_position = 0;
                harness_motion = HarnessMotion::idle;
            }
        }
    }
    if (flyer_motion != FlyerMotion::idle) {
        if (flyer_motion == FlyerMotion::untilting) {
            auto const untilting_rate = coaster_style->train_shape.flyer_car_parameters.untilting_rate;
            flyer_position = static_cast<float>(static_cast<double>(flyer_position) - untilting_rate * static_cast<double>(time_step));
            if (flyer_position <= 0) {
                flyer_position = 0;
                flyer_motion = FlyerMotion::idle;
            }
        } else {
            auto const tilting_rate = coaster_style->train_shape.flyer_car_parameters.tilting_rate;
            flyer_position = static_cast<float>(tilting_rate * static_cast<double>(time_step) + static_cast<double>(flyer_position));
            if (flyer_position >= 1) {
                flyer_position = 1;
                flyer_motion = FlyerMotion::idle;
            }
        }
    }
    auto const time = static_cast<double>(time_step);
    auto const forward_distance = velocity * time;
    auto const distance = reversed ? -forward_distance : forward_distance;
    wheel_travel = static_cast<float>(distance + static_cast<double>(wheel_travel));
    for (auto const& gear : gears) {
        auto& roll_thing = *gear;
        roll_thing.update(time_step);
    }
    for (auto const& car : cars) {
        auto& roll_thing = *car;
        roll_thing.update(time_step);
    }
}

void NLTrain::control(TrainControl command, double value) {
    switch (command) {
    case TrainControl::lash_to_track:
        lashed_to_track = true;
        target_speed_active = false;
        return;
    case TrainControl::unlash_from_track:
        lashed_to_track = false;
        return;
    case TrainControl::control_target_speed:
        lashed_to_track = false;
        target_speed_active = true;
        return;
    case TrainControl::release_target_speed:
        target_speed_active = false;
        target_speed = 0;
        return;
    case TrainControl::open_harness:
        if (harness_motion == HarnessMotion::opening) {
            return;
        }
        if (harness_motion == HarnessMotion::closing) {
            harness_closing_sound.stop_immediately();
        }
        harness_motion = HarnessMotion::opening;
        if (harness_position == 1) {
            return;
        }
        harness_opening_sound.start_immediately();
        return;
    case TrainControl::close_harness:
        if (harness_motion == HarnessMotion::closing) {
            return;
        }
        if (harness_motion == HarnessMotion::opening) {
            harness_opening_sound.stop_immediately();
        }
        harness_motion = HarnessMotion::closing;
        if (harness_position == 0) {
            return;
        }
        harness_closing_sound.start_immediately();
        return;
    case TrainControl::tilt_flyer:
        if (flyer_motion == FlyerMotion::tilting) {
            return;
        }
        if (flyer_motion == FlyerMotion::untilting) {
            flyer_untilting_sound.stop_immediately();
        }
        flyer_motion = FlyerMotion::tilting;
        flyer_tilting_sound.start_immediately();
        return;
    case TrainControl::untilt_flyer:
        if (flyer_motion == FlyerMotion::untilting) {
            return;
        }
        if (flyer_motion == FlyerMotion::tilting) {
            flyer_tilting_sound.stop_immediately();
        }
        flyer_motion = FlyerMotion::untilting;
        flyer_untilting_sound.start_immediately();
        return;
    case TrainControl::set_target_speed:
        if (target_speed_active) {
            target_speed = value;
        }
        return;
    case TrainControl::lock_spin:
    case TrainControl::unlock_spin: {
        auto const gear_index = static_cast<std::uint64_t>(value);
        if (gear_index >= gears.size()) {
            return;
        }
        auto const car_index = gears[gear_index]->lock_car_index;
        if (!has_car(car_index)) {
            return;
        }
        cars[car_index]->set_spin_unlocked(command == TrainControl::unlock_spin);
        return;
    }
    case TrainControl::lock_swing:
    case TrainControl::unlock_swing: {
        auto const gear_index = static_cast<std::uint64_t>(value);
        if (gear_index >= gears.size()) {
            return;
        }
        auto const& gear = *gears[gear_index];
        auto car_index = gear.lock_car_index;
        if (!has_car(car_index)) {
            car_index = static_cast<std::int16_t>(gear.car_index);
        }
        if (!has_car(car_index)) {
            return;
        }
        cars[car_index]->set_swing_unlocked(command == TrainControl::unlock_swing);
        return;
    }
    case TrainControl::randomize_passengers:
        for (auto const& car : cars) {
            car->randomize_passengers();
        }
        return;
    }
}

RollThing* NLTrain::roll_thing_at(std::int32_t index) const {
    auto const car_count = cars.size();
    if (static_cast<std::size_t>(index) < car_count) {
        return cars[index].get();
    }
    auto const gear_index = static_cast<std::int64_t>(index - static_cast<std::int32_t>(car_count));
    auto const gear_count = gears.size();
    ASSERT_VECTOR_INDEX(static_cast<std::size_t>(gear_index), gear_count);
    return gears[gear_index].get();
}

Gear const& NLTrain::nth_bogie(std::int32_t index) const {
    auto const* gear = gears.data();
    std::int32_t found = -1;
    while (true) {
        if ((*gear)->is_bogie) {
            ++found;
            if (found == index) {
                return **gear;
            }
        }
        ++gear;
    }
}

void NLTrain::remove_from_track() {
    leading_end.track = {};
    trailing_end.track = {};
    position.track = {};
    on_track = false;
    occupied_ranges.clear();
    span_ranges.clear();
    for (auto const& gear : gears) {
        auto& roll_thing = *gear;
        roll_thing.set_on_track(false);
    }
    for (auto const& car : cars) {
        auto& roll_thing = *car;
        roll_thing.set_on_track(false);
    }
}

void NLTrain::set_onboard(bool new_onboard) {
    if (onboard == new_onboard) {
        return;
    }
    onboard = new_onboard;
    if (onboard_streamed_sound != nullptr) {
        onboard_streamed_sound->set_volume(new_onboard ? 1.0f : 0.0f);
    }
    auto play = [](SoundReference const& reference) {
        if (reference.sound != nullptr) {
            reference.sound->play(0);
        }
    };
    if (new_onboard) {
        rolling_sound.stop_immediately();
        wind_sound.stop_immediately();
        play(onboard_rolling_sound);
        play(onboard_wind_sound);
        return;
    }
    onboard_rolling_sound.stop_immediately();
    onboard_wind_sound.stop_immediately();
    play(rolling_sound);
    play(wind_sound);
}

std::int32_t NLTrain::roll_thing_count() const {
    return static_cast<std::int32_t>(gears.size() + cars.size());
}

RollThing* NLTrain::roll_thing(std::int32_t index) const {
    ASSERT(index >= 0);
    return roll_thing_at(index);
}

Gear* NLTrain::bogie(std::int32_t index) const {
    if (index < 0 || !(bogie_count > index)) {
        return nullptr;
    }
    std::int32_t found = -1;
    for (auto const& gear : gears) {
        if (!gear->is_bogie) {
            continue;
        }
        ++found;
        if (found == index) {
            return gear.get();
        }
    }
    return nullptr;
}

std::int32_t NLTrain::view_point_roll_thing_count() const {
    auto const total = roll_thing_count();
    std::int32_t count = 0;
    for (std::int32_t index = 0; index < total; ++index) {
        if (static_cast<std::int32_t>(roll_thing_at(index)->view_points.size()) > 0) {
            ++count;
        }
    }
    return count;
}

RollThing* NLTrain::view_point_roll_thing(std::int32_t index) const {
    auto const total = roll_thing_count();
    std::int32_t found = 0;
    for (std::int32_t position = 0; position < total; ++position) {
        auto* roll_thing = roll_thing_at(position);
        if (static_cast<std::int32_t>(roll_thing->view_points.size()) < 1) {
            continue;
        }
        if (found == index) {
            return roll_thing;
        }
        ++found;
    }
    return nullptr;
}

float NLTrain::squared_distance_to_bogies(engine::Vector3<float> const& point) const {
    auto const count = bogie_count;
    if (count < 1) {
        return std::numeric_limits<float>::max();
    }
    auto previous = nth_bogie(0).bogie_position();
    auto const offset = point - previous;
    auto nearest = offset.z * offset.z + (offset.x * offset.x + offset.y * offset.y);
    for (std::int32_t index = 1; index < count; ++index) {
        auto const current = nth_bogie(index).bogie_position();
        float parameter = 0;
        auto const distance = engine::squared_distance_to_segment(point, previous, current - previous, parameter);
        if (distance < nearest) {
            nearest = distance;
        }
        previous = current;
    }
    return nearest;
}

namespace {
constexpr float MAXIMUM_ROLLING_VOLUME = 0.9f;
constexpr float BRAKING_THRESHOLD = 0.3f;

}

namespace {

float capped_rolling_volume(std::int32_t millibels) {
    auto const gain = millibels_to_gain(millibels);
    return MAXIMUM_ROLLING_VOLUME < gain ? MAXIMUM_ROLLING_VOLUME : gain;
}

struct RollingSounds {
    float pitch = 1.0f;
    float volume = 0;
    float wind_volume = 0;
    float wind_pitch = 1.0f;
};

RollingSounds steel_rolling_sounds(float speed) {
    RollingSounds sounds;
    if (!(speed < 0.1f)) {
        auto const base = std::min(static_cast<std::int32_t>(speed * 7500.0f + -10000.0f), -2600);
        auto millibels = std::min(static_cast<std::int32_t>(speed * 280.0f + static_cast<float>(base)), -1150);
        if (speed > 5.0f) {
            millibels = static_cast<std::int32_t>(static_cast<double>(speed + -5.0f) * -90.0 + static_cast<double>(millibels));
        }
        sounds.volume = capped_rolling_volume(millibels);
    }
    sounds.wind_pitch = speed * 0.015f + 0.66f;
    if (!(static_cast<double>(speed) < 0.1)) {
        sounds.wind_volume = millibels_to_gain(800 - static_cast<std::int32_t>(20000.0f / speed));
    }
    return sounds;
}

RollingSounds wooden_rolling_sounds(float speed) {
    RollingSounds sounds;
    sounds.pitch = (speed * 0.0136f + 0.375f) * 1.4f;
    if (static_cast<double>(speed) < 0.1) {
        sounds.wind_pitch = speed * 0.008f + 0.43f;
        return sounds;
    }
    auto const base = std::min(static_cast<std::int32_t>(speed * 10000.0f + -10000.0f), -2600);
    auto millibels = std::min(static_cast<std::int32_t>(speed * 400.0f + static_cast<float>(base)), -450);
    if (speed > 8.0f) {
        millibels = static_cast<std::int32_t>((speed + -8.0f) * -130.0f + static_cast<float>(millibels));
    }
    sounds.volume = capped_rolling_volume(millibels);
    sounds.wind_pitch = speed * 0.008f + 0.43f;
    auto const wind = speed * 0.048f;
    auto const limited_wind = std::fmin(wind, 0.97f);
    sounds.wind_volume = wind > 0 ? limited_wind : 0.0f;
    return sounds;
}

}

void NLTrain::place_sound(RCSound* sound, std::size_t index, engine::Vector3<float> const& position) {
    if (sound == nullptr) {
        return;
    }
    sound->set_position(index, position);
}

void NLTrain::tune_sound(RCSound* sound, float volume, float pitch) {
    if (sound == nullptr) {
        return;
    }
    sound->set_volume(volume);
    auto const limited = std::fmin(pitch, 10.0f);
    sound->set_pitch(pitch > 0.1f ? limited : 0.1f);
}

void NLTrain::update_braking_sound() {
    auto* const sound = braking_sound.sound.get();
    if (sound == nullptr) {
        return;
    }
    deceleration_average.add(-acceleration);
    auto const average = deceleration_average.average();
    if (speed == 0) {
        if (!braking_sound_playing) {
            return;
        }
        braking_sound_playing = false;
        sound->stop(0.3f);
        return;
    }
    if (!(average > static_cast<double>(BRAKING_THRESHOLD))) {
        if (!braking_sound_playing) {
            return;
        }
        braking_sound_playing = false;
        sound->stop(2.0f);
        return;
    }
    if (!braking_sound_playing) {
        braking_sound_playing = true;
        sound->start_immediately();
    }
    sound->set_volume(static_cast<float>((average + -static_cast<double>(BRAKING_THRESHOLD)) * static_cast<double>(BRAKING_THRESHOLD)));
}

void NLTrain::update_anti_rollback_sound() {
    auto* const sound = anti_rollback_sound.sound.get();
    if (anti_rollback_clicking) {
        if (anti_rollback_sound_playing) {
            return;
        }
        anti_rollback_sound_playing = true;
        if (sound != nullptr) {
            sound->play(0.3f);
        }
        return;
    }
    if (!anti_rollback_sound_playing) {
        return;
    }
    anti_rollback_sound_playing = false;
    if (sound != nullptr) {
        sound->stop(0.5f);
    }
}

void NLTrain::assign_block_node(BlockNode* node) {
    block_node = node;
}

void NLTrain::update_scene_objects(bool visible) {
    for (auto const& gear : gears) {
        gear->update_animations(visible);
    }
    for (auto const& car : cars) {
        car->update_animations(visible);
    }
    for (auto const& gear : gears) {
        if (gear->has_changed(RollThingChange::render_pending)) {
            gear->update_rendered_objects();
        }
    }
    RCSound* streamed_sound = nullptr;
    if (onboard_streamed_sound != nullptr) {
        auto* const sound = onboard_streamed_sound->sound.get();
        streamed_sound = sound->positions.size() == cars.size() ? sound : nullptr;
    }
    std::size_t car_index = 0;
    for (auto const& car : cars) {
        auto& roll_thing = *car;
        if (roll_thing.has_changed(RollThingChange::render_pending)) {
            roll_thing.update_rendered_objects();
            auto const position = engine::narrowed(engine::to_translation(car->frame));
            place_sound(harness_opening_sound.sound.get(), car_index, position);
            place_sound(harness_closing_sound.sound.get(), car_index, position);
            place_sound(streamed_sound, car_index, position);
            place_sound(flyer_tilting_sound.sound.get(), car_index, position);
            place_sound(flyer_untilting_sound.sound.get(), car_index, position);
        }
        ++car_index;
    }
    if (speed > 12.0) {
        wheel_texture_level = 3;
    } else if (speed > 7.0) {
        wheel_texture_level = 2;
    } else if (speed > 2.0) {
        wheel_texture_level = 1;
    } else {
        wheel_texture_level = 0;
    }
    wheel_travel = 0;
    auto const rolling_speed = static_cast<float>(speed);
    auto const gear_count = static_cast<std::int32_t>(gears.size());
    RollingSounds sounds;
    auto const rolling_sound_type = coaster_style->train_shape.rolling_sound_type;
    if (rolling_sound_type == RollingSoundType::steel || rolling_sound_type == RollingSoundType::scenic_railroad) {
        sounds = steel_rolling_sounds(rolling_speed);
    } else if (rolling_sound_type == RollingSoundType::wooden) {
        sounds = wooden_rolling_sounds(rolling_speed);
    }
    update_braking_sound();
    if (gear_count == 0) {
        return;
    }
    tune_sound(rolling_sound.sound.get(), sounds.volume, sounds.pitch);
    tune_sound(onboard_rolling_sound.sound.get(), sounds.volume, sounds.pitch);
    tune_sound(wind_sound.sound.get(), sounds.wind_volume, sounds.wind_pitch);
    tune_sound(onboard_wind_sound.sound.get(), sounds.wind_volume, sounds.wind_pitch);
    update_anti_rollback_sound();
    for (std::int32_t gear_index = 0; gear_index < gear_count; ++gear_index) {
        auto const position = engine::narrowed(engine::to_translation(gears[gear_index]->frame));
        auto const index = static_cast<std::size_t>(gear_index);
        place_sound(rolling_sound.sound.get(), index, position);
        place_sound(wind_sound.sound.get(), index, position);
        place_sound(anti_rollback_sound.sound.get(), index, position);
        place_sound(braking_sound.sound.get(), index, position);
    }
}
bool NLTrain::has_car(std::int32_t car_index) const {
    return car_index >= 0 && car_index < static_cast<std::int32_t>(cars.size());
}

Car const& NLTrain::car_at(std::int32_t car_index) const {
    auto const car_position = std::size_t{static_cast<std::uint32_t>(car_index)};
    auto const size = cars.size();
    ASSERT_VECTOR_INDEX(car_position, size);
    return *cars[car_position];
}

bool NLTrain::has_bogie(std::int32_t bogie_index) const {
    return bogie_index >= 0 && bogie_index < bogie_count;
}

void NLTrain::add_device_deceleration(double share, double deceleration) {
    auto amount = share * deceleration;
    device_deceleration = device_deceleration + amount;
}

bool NLTrain::at_standstill() const {
    return speed < 0.001;
}

double NLTrain::gravity_acceleration() const {
    double sum = 0;
    double weight = 0;
    for (auto const& gear : gears) {
        if (!gear->is_bogie) {
            continue;
        }
        sum = sum - gear->frame.rows[1][2];
        weight = weight + 1.0;
    }
    if (!(weight >= 0x1p-22)) {
        return 0;
    }
    auto const directed_sum = reversed ? -sum : sum;
    return directed_sum / weight * -config::gravity + 0.0;
}

double NLTrain::limited_velocity(double requested_velocity) const {
    if (minimum_speed_active) {
        auto const minimum = minimum_speed;
        if (maximum_speed_active) {
            auto const maximum = maximum_speed;
            if (minimum > maximum) {
                auto const average = (minimum + maximum) * 0.5;
                if (minimum_speed_priority > maximum_speed_priority) {
                    return minimum;
                }
                if (minimum_speed_priority < maximum_speed_priority) {
                    return maximum;
                }
                return average;
            }
        }
        if (requested_velocity < minimum) {
            requested_velocity = minimum;
        }
    }
    if (maximum_speed_active && requested_velocity > maximum_speed) {
        requested_velocity = maximum_speed;
    }
    return requested_velocity;
}

void NLTrain::update_animations() {
    for (auto const& gear : gears) {
        gear->animate();
    }
    for (auto const& car : cars) {
        car->animate();
    }
}

namespace {
constexpr float ONBOARD_SOUND_RADIUS = 0.7f;
}

NLTrain::NLTrain(std::shared_ptr<CoasterStyle const> const& new_coaster_style) : coaster_style(new_coaster_style) {}

void NLTrain::add_gear(std::shared_ptr<Gear> const& gear, double offset) {
    auto const first_gear = gears.empty();
    auto const lower_limit = first_gear ? 0.0 : -gear->train_offset;
    if (offset < 0) {
        engine::throw_runtime_exception("Invalid dist offset");
    }
    if (first_gear && offset != 0) {
        engine::throw_runtime_exception("Invalid dist offset");
    }
    if (lower_limit > offset) {
        engine::throw_runtime_exception("Invalid dist offset");
    }
    gear->train_offset = -offset;
    gear->train = this;
    gears.push_back(gear);
    length = offset;
    for (auto const& entry : gears) {
        entry->train_point_offset = offset * 0.5 + entry->train_offset;
    }
    auto const& shape = coaster_style->train_shape;
    auto const front_extent = engine::propagating_maximum(shape.front_bumper_distance, 0.0);
    auto const rear_extent = engine::propagating_maximum(shape.rear_bumper_distance, 0.0);
    auto const total_length = front_extent + rear_extent + offset;
    length = total_length;
    bogie_count = 0;
    for (auto const& entry : gears) {
        if (entry->is_bogie != 0) {
            ++bogie_count;
        }
    }
    auto const occupancy = total_length - shape.front_bumper_distance - shape.rear_bumper_distance;
    occupancy_length = occupancy;
    inverse_occupancy_length = !(occupancy >= 0x1p-22) ? 0.0 : 1.0 / occupancy;
    half_length = total_length * 0.5;
    front_length = engine::propagating_maximum(half_length - front_extent, 0.0);
    rear_length = engine::propagating_maximum(half_length - rear_extent, 0.0);
}

std::int32_t NLTrain::add_car(std::shared_ptr<Car> const& car) {
    car->train = this;
    auto const index = static_cast<std::int32_t>(cars.size());
    cars.push_back(car);
    if (onboard_streamed_sound != nullptr) {
        onboard_streamed_sound->sound->store_positions(ONBOARD_SOUND_RADIUS, cars.size(), nullptr);
        onboard_streamed_sound->set_volume(onboard ? 1.0f : 0.0f);
    }
    return index;
}

void NLTrain::set_onboard_streamed_sound(StreamedSoundWrapper* wrapper) {
    if (onboard_streamed_sound.get() == wrapper) {
        return;
    }
    if (onboard_streamed_sound != nullptr) {
        onboard_streamed_sound->stop_immediately();
        onboard_streamed_sound->set_volume(1.0f);
        onboard_streamed_sound.reset();
    }
    onboard_streamed_sound = engine::IntrusivePointer<StreamedSoundWrapper>::retained(wrapper);
    if (wrapper == nullptr) {
        return;
    }
    wrapper->sound->store_positions(ONBOARD_SOUND_RADIUS, cars.size(), nullptr);
    onboard_streamed_sound->set_volume(onboard ? 1.0f : 0.0f);
}

void NLTrain::apply_slot(TrainSlot const& slot) {
    reversed = slot.backwards;
    removed_from_track = slot.removed_from_track;
}

namespace {
constexpr std::int32_t MAXIMUM_GROUP_DRAWS = 12;

constexpr float MINIMUM_PITCH = 0.1f;
}

void NLTrain::play_group_sound(NLTrackTrigger* trigger, std::int32_t gear_index, float volume, float pitch, float variation_weight) {
    if (sound_groups.empty()) {
        return;
    }
    auto const group_count = static_cast<std::int32_t>(sound_groups.size());
    auto group_index = trigger->sound_group_index;
    if (group_index < 0 || group_index >= group_count) {
        trigger->sound_variation_scale = static_cast<float>(sound_group_random.next_fraction());
        group_index = static_cast<std::int32_t>(sound_group_random.next_bits() % group_count);
        for (std::int32_t draws = 1; draws != MAXIMUM_GROUP_DRAWS && group_index == last_sound_group_index; ++draws) {
            group_index = static_cast<std::int32_t>(sound_group_random.next_bits() % group_count);
        }
        trigger->sound_group_index = group_index;
        last_sound_group_index = static_cast<std::uint8_t>(group_index);
    }
    auto const variation_scale = trigger->sound_variation_scale;
    auto& group = sound_groups[group_index];
    auto const previous_index = group.next_sound_index;
    auto next_index = static_cast<std::int32_t>(static_cast<std::uint32_t>(previous_index) + 1);
    group.next_sound_index = next_index;
    auto const sound_count = static_cast<std::int32_t>(group.sounds.size());
    if (sound_count == 0) {
        return;
    }
    if (previous_index < -1 || next_index >= sound_count) {
        next_index = 0;
        group.next_sound_index = 0;
    }
    auto* const reference = group.sounds.data() + static_cast<std::uint32_t>(next_index);
    auto* sound = reference->sound.get();
    if (sound != nullptr) {
        sound->stop_immediately();
    }
    if (sound == nullptr) {
        return;
    }
    auto const& frame = gears[gear_index]->frame;
    auto const x = static_cast<float>(frame.rows[0][3]);
    auto const y = static_cast<float>(frame.rows[1][3]);
    auto const z = static_cast<float>(frame.rows[2][3]);
    if (sound->position.x != x || sound->position.y != y || sound->position.z != z) {
        sound->position.x = x;
        sound->position.y = y;
        sound->position.z = z;
        sound->mark_changed(SoundChange::positions);
        sound = reference->sound.get();
        if (sound == nullptr) {
            return;
        }
    }
    auto const remaining_weight = 1.0f - variation_weight;
    auto const weighted_scale = variation_weight * variation_scale + remaining_weight;
    auto const target_volume = weighted_scale * volume;
    if (sound->volume != target_volume) {
        sound->volume = target_volume;
        sound->mark_changed(SoundChange::gain);
    }
    auto const limited_pitch = std::fmin(pitch, 10.0f);
    sound->set_pitch(pitch > MINIMUM_PITCH ? limited_pitch : MINIMUM_PITCH);
    sound->start_immediately();
}

namespace {
constexpr RCSoundOption exact_path_options = {};

constexpr std::size_t GROUP_SOUND_COUNT_SCENIC = 5;

constexpr std::size_t GROUP_COUNT_SCENIC = 6;

constexpr std::size_t GROUP_SOUND_COUNT_EXPERIMENTAL = 15;

constexpr std::size_t GROUP_COUNT_EXPERIMENTAL = 5;

constexpr float ROLLING_POSITIONS_RADIUS = 0.45f;

constexpr float STEEL_ROLLOFF = 0.6f;

constexpr float LIFT_REFERENCE_DISTANCE = 0.8f;

constexpr float CHAIN_VOLUME = 0.3f;

SoundReferenceGroup& emplace_sound_group(std::vector<SoundReferenceGroup>& groups) {
    return groups.emplace_back();
}
}

void NLTrain::start_group_loading_scenic(engine::JobState* job) {
    sound_groups.clear();
    for (std::int32_t group_number = 1; group_number != GROUP_COUNT_SCENIC + 1; ++group_number) {
        std::array<char, 0x100> name;
        std::snprintf(name.data(), name.size(), "scenicrailroad/sounds/track%d_mono.wav", group_number);
        auto& group = emplace_sound_group(sound_groups);
        for (std::size_t index = 0; index != GROUP_SOUND_COUNT_SCENIC; ++index) {
            auto* const reference = &group.sounds.emplace_back();
            auto path = nolimits2_resource_path();
            path.append_component(name.data());
            RCSoundOption const options = exact_path_options;
            reference->install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 1.0f, 4.0f, 8.0f));
            reference->configure_group_sound();
        }
    }
}

void NLTrain::start_group_loading_experimental(engine::JobState* job) {
    sound_groups.clear();
    for (std::int32_t group_number = 0; group_number != GROUP_COUNT_EXPERIMENTAL; ++group_number) {
        std::array<char, 0x100> name;
        std::snprintf(name.data(), name.size(), "base:data/experimental/schwarzkopf_roll_noise%d.wav", group_number);
        auto& group = emplace_sound_group(sound_groups);
        for (std::size_t index = 0; index != GROUP_SOUND_COUNT_EXPERIMENTAL; ++index) {
            auto* const reference = &group.sounds.emplace_back();
            {
                engine::FilePath path(name.data());
                RCSoundOption const options = exact_path_options;
                reference->install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 1.0f, 20.0f, 30.0f));
            }
            reference->configure_group_sound();
        }
    }
}

void NLTrain::load_anti_rollback_sound(engine::JobState* job, AntirollBackSound sound_type, bool wooden_type, std::int32_t count) {
    auto const wooden_default = wooden_type ? AntirollBackSound::wooden_chain : AntirollBackSound::none;
    auto const selected = sound_type == AntirollBackSound::none ? wooden_default : sound_type;
    RCSoundOption const options = exact_path_options;
    std::shared_ptr<RCSound> loaded;
    if (selected == AntirollBackSound::wooden_chain) {
        engine::FilePath const path("base:data/sounds/coaster/woodychain.wav");
        loaded = RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.4f, LIFT_REFERENCE_DISTANCE,
                                                                    3.6f);
    } else if (selected == AntirollBackSound::hybrid) {
        engine::FilePath const path("base:data/sounds/coaster/rmc_lift_loop_mono.wav");
        loaded = RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.8f, 4.0f, 7.0f);
    } else if (selected == AntirollBackSound::bobsled) {
        engine::FilePath const path("base:data/sounds/coaster/BC_Klotten_Lift_mono.wav");
        loaded = RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, CHAIN_VOLUME, LIFT_REFERENCE_DISTANCE, 5.0f);
    } else {
        engine::FilePath const path("base:data/sounds/coaster/newchain_mono.wav");
        loaded = RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, CHAIN_VOLUME, LIFT_REFERENCE_DISTANCE, 6.0f);
    }
    anti_rollback_sound.install(std::move(loaded));
    anti_rollback_sound.place_zoned(ROLLING_POSITIONS_RADIUS, static_cast<std::size_t>(static_cast<std::int64_t>(count)));
}

void NLTrain::start(engine::JobState* job) {
    onboard = false;
    deceleration_average.index = 0;
    deceleration_average.count = 0;
    deceleration_average.inverse_count = 0;
    target_speed = 0;
    velocity = 0;
    speed = 0;
    acceleration = 0;
    step_distance = 0;
    standstill_time = 0;
    flyer_position = 1.0f;
    harness_position = 0.0f;
    flyer_motion = FlyerMotion::idle;
    harness_motion = HarnessMotion::idle;
    anti_rollback_sound_playing = false;
    lashed_to_track = true;
    target_speed_active = false;
    if (block_node != nullptr) {
        if (block_node->station() != nullptr) {
            flyer_position = 0.0f;
            harness_position = 1.0f;
        }
        auto* const section = block_node->section;
        if (section != nullptr) {
            lashed_to_track = section->settings.type == SectionType::storage;
        }
    }
    auto* const style = owner_coaster->style.get();
    minimum_speed_active = false;
    maximum_speed_active = false;
    anti_rollback_clicking = false;
    device_acceleration = 0;
    device_deceleration = 0;
    minimum_speed = 0;
    maximum_speed = 0;
    minimum_speed_priority = 0;
    maximum_speed_priority = 0;
    wheel_texture_level = 0;
    wheel_travel = 0;
    harness_sound = owner_coaster->harness_sound;
    if (harness_sound == HarnessSound::style) {
        harness_sound = style->train_shape.default_harness_sound;
    }
    if (!cars.empty()) {
        auto const car_count = cars.size();
        if (harness_sound == HarnessSound::hydraulic) {
            {
                engine::FilePath const path("base:data/sounds/coaster/hydraulic5_open.flac");
                harness_closing_sound.load_station_sound(job, path, car_count, 1.0f, EnvironmentMode::unprocessed);
            }
            {
                engine::FilePath const path("base:data/sounds/coaster/hydraulic6_open.flac");
                harness_opening_sound.load_station_sound(job, path, car_count, 1.0f, EnvironmentMode::unprocessed);
            }
        } else if (harness_sound == HarnessSound::none) {
            harness_closing_sound.reset();
            harness_opening_sound.reset();
        } else {
            {
                engine::FilePath const path("base:data/sounds/coaster/harnessclose_mono.wav");
                harness_closing_sound.load_station_sound(job, path, car_count, 0.6f, EnvironmentMode::zoned);
            }
            {
                engine::FilePath const path("base:data/sounds/coaster/harnessopen_mono.wav");
                harness_opening_sound.load_station_sound(job, path, car_count, 0.6f, EnvironmentMode::zoned);
            }
        }
        auto const& shape = style->train_shape;
        if (!shape.lowered_seats_object.text.empty()) {
            flyer_tilting_sound.load_station_sound(job, shape.lowered_seats_object, car_count, 0.6f, EnvironmentMode::zoned);
        }
        if (!shape.raised_seats_object.text.empty()) {
            flyer_untilting_sound.load_station_sound(job, shape.raised_seats_object, car_count, 0.6f, EnvironmentMode::zoned);
        }
    }
    for (auto const& gear : gears) {
        auto& roll_thing = *gear;
        roll_thing.reset(job);
    }
    for (auto const& car : cars) {
        auto& roll_thing = *car;
        roll_thing.reset(job);
    }
    auto const gear_count = gears.size();
    if (static_cast<std::uint32_t>(gear_count) == 0) {
        return;
    }
    auto const signed_gear_count = static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(gear_count)));
    RCSoundOption const options = exact_path_options;
    auto const rolling_sounds_muted = owner_coaster->mute_trains_roll;
    auto const rolling_sound_type = coaster_style->train_shape.rolling_sound_type;
    if (!rolling_sounds_muted && rolling_sound_type == RollingSoundType::wooden) {
        {
            engine::FilePath const path("base:data/sounds/coaster/woodycnoisea_mono.wav");
            rolling_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.0f, 4.0f, 10.0f));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/woodycnoisea.wav");
            onboard_rolling_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.0f, 4.0f, 10.0f));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/woodycnoiseb_mono.wav");
            wind_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.0f, 19.0f, 23.0f));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/woodycnoiseb.wav");
            onboard_wind_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.0f, 19.0f, 23.0f));
        }
    } else if (!rolling_sounds_muted) {
        {
            engine::FilePath const path("base:data/sounds/coaster/steelroll_slow_mono.wav");
            rolling_sound.install(RCSoundLayer::instance()->load_sound(job, &path, &options, 0.0f, 3.0f, STEEL_ROLLOFF));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/steelroll_slow.wav");
            onboard_rolling_sound.install(RCSoundLayer::instance()->load_sound(job, &path, &options, 0.0f, 3.0f, STEEL_ROLLOFF));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/steelroll_fast_mono.wav");
            wind_sound.install(RCSoundLayer::instance()->load_sound(job, &path, &options, 0.0f, 20.0f, 2.0f));
        }
        {
            engine::FilePath const path("base:data/sounds/coaster/steelroll_fast.wav");
            onboard_wind_sound.install(RCSoundLayer::instance()->load_sound(job, &path, &options, 0.0f, 20.0f, 2.0f));
        }
    }
    if (!rolling_sounds_muted && rolling_sound_type == RollingSoundType::scenic_railroad) {
        auto path = nolimits2_resource_path();
        engine::FilePath const relative("scenicrailroad/sounds/braking.wav");
        path.append_path(relative);
        braking_sound.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, 0.0f, 3.0f, 10.0f));
    }
    braking_sound.place_zoned(ROLLING_POSITIONS_RADIUS, signed_gear_count);
    rolling_sound.place_zoned(ROLLING_POSITIONS_RADIUS, signed_gear_count);
    auto* wind = wind_sound.sound.get();
    auto wind_missing = true;
    if (wind != nullptr) {
        wind->store_positions(ROLLING_POSITIONS_RADIUS, signed_gear_count, nullptr);
        wind = wind_sound.sound.get();
        if (wind != nullptr) {
            wind_missing = false;
            wind->zone_environment();
        }
    }
    onboard_rolling_sound.make_onboard_relative();
    onboard_wind_sound.make_onboard_relative();
    if (auto* const rolling = rolling_sound.sound.get(); rolling != nullptr) {
        rolling->start_fading_in_at_full_gain();
    }
    if (!wind_missing) {
        wind->start_fading_in_at_full_gain();
    }
    auto const sound_set = style->train_shape.default_train_sound_set;
    if (sound_set == TrainSoundSet::experimental) {
        start_group_loading_experimental(job);
    } else if (sound_set == TrainSoundSet::scenic) {
        start_group_loading_scenic(job);
    }
    last_sound_group_index = 0;
    auto const* const track_style = style->track_style.get();
    load_anti_rollback_sound(job, track_style->chain.antiroll_back_sound, rolling_sound_type == RollingSoundType::wooden,
                             static_cast<std::int32_t>(gear_count));
}

void NLTrain::stop_running() {
    target_speed_active = false;
    flyer_motion = FlyerMotion::idle;
    deceleration_average.index = 0;
    deceleration_average.count = 0;
    deceleration_average.inverse_count = 0;
    harness_motion = HarnessMotion::idle;
    target_speed = 0;
    velocity = 0;
    speed = 0;
    acceleration = 0;
    step_distance = 0;
    standstill_time = 0;
    flyer_position = 1.0f;
    harness_position = 0.0f;
    wheel_texture_level = 0;
    for (auto const& car : cars) {
        auto& roll_thing = *car;
        roll_thing.update_animations();
    }
    for (auto const& gear : gears) {
        auto& roll_thing = *gear;
        roll_thing.update_animations();
    }
    harness_closing_sound.reset();
    harness_closing_sound.reset();
    if (onboard_streamed_sound != nullptr) {
        onboard_streamed_sound->stop_immediately();
        onboard_streamed_sound.reset();
    }
    flyer_tilting_sound.reset();
    flyer_untilting_sound.reset();
    reset_sounds();
}
}
