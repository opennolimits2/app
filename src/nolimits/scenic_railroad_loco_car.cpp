#include "nolimits/scenic_railroad_loco_car.hpp"

#include "engine/file_path.hpp"
#include "engine/game_object.hpp"
#include "engine/moving_mesh_object.hpp"
#include "engine/node.hpp"
#include "engine/noise.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "engine/spline.hpp"
#include "engine/string_tools.hpp"
#include "engine/vector.hpp"
#include "nolimits/back_balanced_car.hpp"
#include "nolimits/car.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/gear.hpp"
#include "nolimits/rc_sound_loading.hpp"
#include "nolimits/roll_thing_objects.hpp"
#include "nolimits/scenic_railroad_chuff_cycle.hpp"
#include "nolimits/section.hpp"
#include "nolimits/train.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace nolimits {
namespace {
constexpr double ENGINE_START_THRESHOLD = 0.0001;
constexpr float STEAM_RAMP_LENGTH = 0.3f;
constexpr float STEAM_PITCH_FLOOR = 0.1f;
constexpr float IDLE_VOLUME_RATE = 0.02f;

bool apply_channel_animation_time(std::vector<engine::IntrusivePointer<engine::GameObject>> const& objects, double time) {
    auto changed = false;
    for (auto const& object : objects) {
        changed = set_animation_time(*object, time) || changed;
    }
    return changed;
}

}

void ScenicRailroadLocoCar::restart_engine_sound() {
    auto const sky_light = sky_light_factor;
    sound_toggle = (sound_toggle + 1) % 2;
    auto* const sound = (&first_engine_sound + sound_toggle)->sound.get();
    if (sound == nullptr) {
        return;
    }
    auto const light = static_cast<double>(sky_light);
    if (sound->pitch != 1.0f) {
        sound->pitch = 1.0f;
        sound->mark_changed(SoundChange::pitch);
    }
    auto const environment_mode = light < 0.7 ? EnvironmentMode::zoned : EnvironmentMode::dry;
    if (sound->environment_mode != environment_mode) {
        sound->environment_mode = environment_mode;
        sound->mark_changed(SoundChange::environment_mode);
    }
    sound->state = SoundState::playing;
    sound->restart = true;
    sound->fade_rate = 0.0f;
    sound->gain = sound->volume;
    sound->target_gain = sound->volume;
}

namespace {
void smooth_toward(float& value, float target, float rate, float time_step) {
    auto const current = value;
    if (current < target) {
        auto const next = rate * time_step + current;
        value = next;
        if (next >= target) {
            value = target;
        }
        return;
    }
    if (!(current > target)) {
        return;
    }
    auto const next = current - rate * time_step;
    value = next;
    if (next <= target) {
        value = target;
    }
}

}

void ScenicRailroadLocoCar::animate_channel(std::size_t index, double value, double scaled) {
    channel_values[index] = value;
    auto const& objects = channel_objects[index];
    if (objects.empty()) {
        return;
    }
    if (apply_channel_animation_time(objects, scaled)) {
        mark_changed(RollThingChange::objects_changed);
    }
}

ScenicRailroadLocoCar::~ScenicRailroadLocoCar() {
    steam_loco_loop_sound.reset();
    third_engine_sound.reset();
    steam_idle_loop_sound.reset();
    second_engine_sound.reset();
    first_engine_sound.reset();
}

void ScenicRailroadLocoCar::update_animations() {
    first_engine_sound.reset();
    second_engine_sound.reset();
    for (auto& objects : channel_objects) {
        objects.clear();
    }
    steam_loco_loop_sound.reset();
    steam_loco_loop_playing = false;
    steam_idle_loop_sound.reset();
    third_engine_sound.reset();
    station_sound_playing = false;
}

void ScenicRailroadLocoCar::update_steam_sound(double train_speed) {
    constexpr engine::Vector3<double> OFFSET = {.x = 0.0, .y = 0.5, .z = -1.3f};
    auto const scaled = static_cast<float>(train_speed * 0.26f);
    if (!(static_cast<double>(scaled) > 0.01)) {
        if (!steam_loco_loop_playing) {
            return;
        }
        steam_loco_loop_playing = false;
        if (steam_loco_loop_sound.sound != nullptr) {
            steam_loco_loop_sound.sound->stop(7.0f);
        }
        return;
    }
    auto const ramp = scaled < STEAM_RAMP_LENGTH ? scaled / STEAM_RAMP_LENGTH : 1.0f;
    auto const point = frame.transform_point(OFFSET);
    auto* const sound = steam_loco_loop_sound.sound.get();
    if (sound == nullptr) {
        steam_loco_loop_playing = true;
        return;
    }
    sound->set_sound_position(static_cast<float>(point.x), static_cast<float>(point.y), static_cast<float>(point.z));
    if (steam_loco_loop_sound.sound == nullptr) {
        steam_loco_loop_playing = true;
        return;
    }
    auto const raised = engine::propagating_minimum(engine::propagating_maximum(scaled, STEAM_RAMP_LENGTH), 2.0f);
    auto const limited = std::fmin(raised, 10.0f);
    auto const pitch = raised > STEAM_PITCH_FLOOR ? limited : STEAM_PITCH_FLOOR;
    if (sound->pitch != pitch) {
        sound->pitch = pitch;
        sound->mark_changed(SoundChange::pitch);
    }
    if (sound->volume != ramp) {
        sound->volume = ramp;
        sound->target_gain = ramp;
        sound->mark_changed(SoundChange::gain);
    }
    if (steam_loco_loop_playing) {
        return;
    }
    steam_loco_loop_playing = true;
    sound->play(3.0f);
}

void ScenicRailroadLocoCar::update(float time_step) {
    auto* const train = this->train;
    if (train == nullptr) {
        return;
    }
    auto const velocity = train->velocity;
    auto const train_speed = train->speed;
    bool const lashed = train->lashed_to_track;
    if (state == LocoState::running) {
        if (train_speed <= ENGINE_START_THRESHOLD) {
            state = LocoState::idle;
        }
    } else if (train_speed > ENGINE_START_THRESHOLD) {
        chuff_cycle.begin();
        state = LocoState::running;
    }
    chuff_cycle.advance(time_step);
    auto const lashed_flag = !lashed;
    unlashed = lashed_flag;
    moving = train_speed > 0.0;
    first_timer_active = first_timer > 0.0f;
    auto const step = static_cast<double>(time_step);
    elapsed = elapsed + step;
    float volume_target;
    float volume_rate;
    if (lashed) {
        volume_target = 0.0f;
        volume_rate = IDLE_VOLUME_RATE;
    } else if (train_speed > 0.0) {
        auto const noise = engine::perlin_noise_3d(static_cast<float>(elapsed * 3.0), 0.0f, 0.0f);
        auto const unit_noise = noise * 0.5f + 0.5f;
        volume_target = unit_noise * -0.1f + 0.8f;
        volume_rate = 3.0f;
    } else {
        volume_target = first_timer > 0.0f ? 0.7f : 0.9f;
        volume_rate = IDLE_VOLUME_RATE;
    }
    smooth_toward(smoothed_volume, volume_target, volume_rate, time_step);
    last_unlashed = lashed_flag;
    speed = velocity;
    auto pitch_target = 0.5f;
    if (!lashed) {
        pitch_target = 0.0f;
        if (!(velocity < 0.0)) {
            pitch_target = 0.5f;
            if (velocity > 0.0) {
                pitch_target = 1.0f;
            }
        }
    }
    auto const pitch_current = smoothed_pitch;
    if (!(pitch_current == pitch_target)) {
        if (pitch_current < pitch_target) {
            auto const next = time_step * 3.0f + pitch_current;
            smoothed_pitch = next;
            if (next >= pitch_target) {
                smoothed_pitch = pitch_target;
            }
        } else if (pitch_current > pitch_target) {
            auto const next = time_step * -3.0f + pitch_current;
            smoothed_pitch = next;
            if (next <= pitch_target) {
                smoothed_pitch = pitch_target;
            }
        }
    }
    update_steam_sound(train_speed);
    auto current_first_timer = first_timer;
    if (current_first_timer != 0.0f) {
        current_first_timer = current_first_timer - time_step;
        first_timer = current_first_timer;
        if (current_first_timer < 0.0f) {
            if (steam_idle_loop_sound.sound != nullptr) {
                steam_idle_loop_sound.sound->stop(1.0f);
            }
            first_timer = 0.0f;
            second_timer = -1.0f;
            current_first_timer = 0.0f;
        }
    }
    auto current_second_timer = second_timer;
    if (current_second_timer > 0.0f) {
        current_second_timer = current_second_timer - time_step;
        second_timer = current_second_timer;
        if (current_second_timer < 0.0f) {
            second_timer = 0.0f;
            current_second_timer = 0.0f;
        }
    }
    if (velocity == 0.0) {
        if (!lashed) {
            if (current_second_timer == -1.0f) {
                second_timer = static_cast<float>(engine::random_fraction() + 2.0);
            } else if (current_second_timer == 0.0f) {
                if (auto* const sound = steam_idle_loop_sound.sound.get()) {
                    sound->set_sound_position(static_cast<float>(frame.rows[0][3]), static_cast<float>(frame.rows[1][3]),
                                              static_cast<float>(frame.rows[2][3]));
                    if (steam_idle_loop_sound.sound != nullptr) {
                        steam_idle_loop_sound.sound->play(0.5f);
                    }
                }
                first_timer = static_cast<float>(engine::random_fraction() * 6.0 + 3.0);
            }
        }
    } else {
        if (current_first_timer != 0.0f) {
            if (steam_idle_loop_sound.sound != nullptr) {
                steam_idle_loop_sound.sound->stop(1.0f);
            }
            first_timer = 0.0f;
        }
        phase = std::fmod(velocity * step * rate + phase, 1.0);
        if (channel_values[0] != phase) {
            animate_channel(0, phase, phase * channel_scales[0]);
        }
    }
    auto const ratio = train_speed / (1609.0 / 120.0);
    auto const clamped_ratio = ratio > 0.0 ? std::fmin(ratio, 1.0) : 0.0;
    if (channel_values[9] != clamped_ratio) {
        animate_channel(9, clamped_ratio, clamped_ratio * channel_scales[9]);
    }
    auto const volume_value = static_cast<double>(smoothed_volume);
    if (channel_values[8] != volume_value) {
        animate_channel(8, volume_value, channel_scales[8] * volume_value);
    }
    auto const pitch_value = static_cast<double>(smoothed_pitch);
    if (channel_values[3] != pitch_value) {
        animate_channel(3, pitch_value, channel_scales[3] * pitch_value);
    }
    if (static_cast<std::int32_t>(train->gears.size()) < 1) {
        return;
    }
    auto const is_station = [](NLTrackPos& position) {
        auto* const section = position.track.segmentation()->section_at(position.step_coord);
        return section != nullptr && section->settings.type == SectionType::station;
    };
    auto const stop_station_sound = [&] {
        if (!station_sound_playing) {
            return;
        }
        station_sound_playing = false;
        if (third_engine_sound.sound != nullptr) {
            third_engine_sound.sound->stop(3.0f);
        }
    };
    if (!(train_speed > 0.0)) {
        stop_station_sound();
        return;
    }
    auto const origin = train->gears[0]->bogie_positions[0];
    auto probe = origin;
    auto found = is_station(probe);
    if (!found) {
        probe = origin;
        if (auto const* const coaster = probe.track.coaster()) {
            coaster->move_position(10.0, probe, TrackTrace::center, false, nullptr);
        }
        found = is_station(probe);
    }
    if (!found) {
        probe = origin;
        if (auto const* const coaster = probe.track.coaster()) {
            coaster->move_position(-5.0, probe, TrackTrace::center, false, nullptr);
        }
        found = is_station(probe);
    }
    if (!found) {
        stop_station_sound();
        return;
    }
    if (station_sound_playing) {
        return;
    }
    station_sound_playing = true;
    if (third_engine_sound.sound != nullptr) {
        third_engine_sound.sound->play(0.5f);
    }
}

void ScenicRailroadLocoCar::reset(void* context) {
    for (auto& element : restraint_animations) {
        element.value = -1.0;
    }
    elapsed = 0.0;
    unlashed = false;
    first_timer_active = false;
    moving = false;
    smoothed_pitch = 0.5f;
    last_unlashed = false;
    speed = 0.0;
    state = LocoState::idle;
    for (std::size_t index = 0; index != channel_objects.size(); ++index) {
        channel_scales[index] = 0.0;
        channel_objects[index].clear();
    }
    for (auto const& rendered : rendered_objects) {
        auto* const object = rendered.object.get();
        auto any = false;
        auto const count = child_count(object, any);
        if (!any) {
            continue;
        }
        for (std::uint32_t child_index = 0; child_index != count; ++child_index) {
            auto* const child = child_at(object, child_index);
            if (child == nullptr) {
                continue;
            }
            auto* const mesh = dynamic_cast<engine::MovingMeshObject*>(child);
            if (mesh == nullptr) {
                continue;
            }
            auto* const node = mesh->mesh_node.get();
            if (node == nullptr) {
                continue;
            }
            for (std::size_t index = 0; index != channel_objects.size(); ++index) {
                char name[0x100];
                std::snprintf(name, sizeof(name), "ANIM%c%cATION", static_cast<int>('0' + index / 10), static_cast<int>('0' + index % 10));
                if (!engine::starts_with(node->name.c_str(), name)) {
                    continue;
                }
                double minimum;
                double maximum;
                if (!node->time_range(&minimum, &maximum)) {
                    continue;
                }
                channel_objects[index].push_back(engine::IntrusivePointer<engine::GameObject>::retained(mesh));
                channel_scales[index] = maximum < channel_scales[index] ? channel_scales[index] : maximum;
            }
        }
    }
    sound_toggle = 0;
    station_sound_playing = false;
    auto* const job = static_cast<engine::JobState*>(context);
    auto const resource_path = nolimits2_resource_path();
    auto const load_sound = [&](SoundReference& reference, char const* path_text, float volume, float reference_distance, float maximum_distance) {
        auto path = resource_path;
        {
            engine::FilePath const relative(path_text);
            path.append_path(relative);
        }
        RCSoundOption const options{};
        reference.install(RCSoundLayer::instance()->load_sound_with_maximum_distance(job, &path, &options, volume, reference_distance, maximum_distance));
    };
    auto const prepare_positional_sound = [](SoundReference& reference, bool locked) {
        auto* const sound = reference.sound.get();
        if (sound == nullptr) {
            return;
        }
        if (sound->environment_mode != EnvironmentMode::zoned) {
            sound->environment_mode = EnvironmentMode::zoned;
            sound->mark_changed(SoundChange::environment_mode);
        }
        sound->set_start_position_locked(locked);
    };
    load_sound(first_engine_sound, "scenicrailroad/sounds/whistle.wav", 1.0f, 4.0f, 14.0f);
    load_sound(second_engine_sound, "scenicrailroad/sounds/whistle.wav", 1.0f, 4.0f, 14.0f);
    load_sound(steam_idle_loop_sound, "scenicrailroad/sounds/steam_idle_loop.wav", 0.8f, 5.0f, 7.0f);
    prepare_positional_sound(steam_idle_loop_sound, false);
    load_sound(steam_loco_loop_sound, "scenicrailroad/sounds/steam_loco_loop2.wav", 1.0f, 7.0f, 20.0f);
    prepare_positional_sound(steam_loco_loop_sound, false);
    steam_loco_loop_playing = false;
    load_sound(third_engine_sound, "scenicrailroad/sounds/trainbell_loop.wav", 0.7f, 4.0f, 6.5f);
    prepare_positional_sound(third_engine_sound, true);
    first_timer = 0.0f;
    second_timer = -1.0f;
}

void ScenicRailroadLocoCar::update_object_frames() {
    Car::update_object_frames();
    auto const upper_point = frame.transform_point({.x = 0.0, .y = static_cast<double>(2.7f), .z = static_cast<double>(0.7f)});
    auto const upper_position = engine::narrowed(upper_point);
    first_engine_sound.set_position(upper_position);
    second_engine_sound.set_position(upper_position);
    auto const lower_point = frame.transform_point({.x = 0.0, .y = static_cast<double>(2.7f), .z = 0.0});
    third_engine_sound.set_position(engine::narrowed(lower_point));
}

ScenicRailroadLocoCar::ScenicRailroadLocoCar(std::int32_t index, double new_rate)
    : BackBalancedCar(index) {
    chuff_cycle.owner = this;
    chuff_cycle.elapsed = 0.0f;
    chuff_cycle.first_duration = 0.0f;
    chuff_cycle.second_duration = 0.0f;
    chuff_cycle.third_duration = 0.0f;
    chuff_cycle.phase = ChuffPhase::idle;
    unlashed = false;
    first_timer_active = false;
    moving = false;
    elapsed = 0.0;
    smoothed_volume = 0.0f;
    last_unlashed = false;
    speed = 0.0;
    smoothed_pitch = 0.0f;
    sound_toggle = 0;
    state = LocoState::initial;
    phase = 0.0;
    rate = new_rate;
    channel_scales = {};
    channel_values = {};
    first_timer = 0.0f;
    second_timer = -1.0f;
    station_sound_playing = false;
    steam_loco_loop_playing = false;
}
}
