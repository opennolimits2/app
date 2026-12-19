#include "nolimits/play_frame.hpp"
#include "engine/scalar_math.hpp"
#include "engine/engine_initialization.hpp"

#include "engine/allege.hpp"
#include "engine/controller_state.hpp"
#include "engine/depth_of_field_parameters.hpp"
#include "engine/engine.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/exposure.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/mutex.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/renderer.hpp"
#include "engine/parallel_options.hpp"
#include "engine/parallel.hpp"
#include "engine/renderer_context.hpp"
#include "engine/spin_lock.hpp"
#include "engine/system.hpp"
#include "engine/tick_entity_data.hpp"
#include "nolimits/engine_owned_instance.hpp"
#include "nolimits/ride_control.hpp"
#include "engine/time_service.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/video_stream.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/bwd_off_fwd_switchable_device.hpp"
#include "nolimits/switchable_device.hpp"
#include "nolimits/transport_device.hpp"
#include "nolimits/device.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/frame_averager.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/coaster_update_job.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/play_event.hpp"
#include "nolimits/play.hpp"
#include "nolimits/park.hpp"
#include "nolimits/player_walk_view.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/render_scene.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/section.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/track.hpp"
#include "nolimits/time_statistics.hpp"
#include "nolimits/train.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <new>
#include <numbers>
#include <stdexcept>
#include <utility>
#include <vector>

#ifdef EXTENSION
#include "nolimits/lua/lua_scripts.hpp"
#endif

namespace nolimits {
namespace {
NLTrain* listener_train = nullptr;
engine::SpinLock pending_effect_callbacks_lock;
std::vector<engine::IntrusivePointer<engine::RefObject>> pending_effect_callbacks;
}

namespace {
constexpr auto mouse_mode_hidden_cursor = 3;
constexpr auto mouse_mode_shown_cursor = 2;
constexpr auto mouse_mode_menu = 4;
constexpr auto FOCUS_SINE_DIVISOR = 10.0f;
constexpr auto FOCUS_PI = std::numbers::pi_v<float>;

constexpr auto MAXIMUM_STEP_DURATION = 0.04;
constexpr auto WIND_SECONDARY_SCALE = 0.3f;
constexpr auto WIND_PRIMARY_BASE = 0.7f;
constexpr auto COMFORT_EXPONENT = 0.3f;
constexpr auto script_run_flag = 1;
constexpr auto PROFILE_VIEWS_STEP = 6;
constexpr auto PROFILE_SCRIPT_STEP = 7;
constexpr auto PROFILE_DEFERRED_STEP = 11;
constexpr auto PROFILE_FINISH_STEP = 12;

void profile_step(std::int32_t index) {
    if (!view_profiling_active()) {
        return;
    }
    auto* const statistics = TimeStatistics::instance();
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    statistics->accumulate(index, now - statistics->interval_start_milliseconds);
    statistics->interval_start_milliseconds = now;
}

}

bool Ride::ride_on_active_section(NLTrain const* ridden_train) const {
    auto const* const ride_coaster = coaster.get();
    if (ride_coaster == nullptr) {
        return false;
    }
    auto const track_count = static_cast<std::uint32_t>(ride_coaster->tracks.size());
    if (static_cast<std::int32_t>(track_count) < 1) {
        return false;
    }
    for (std::uint64_t index = 0; index != track_count; ++index) {
        ASSERT_VECTOR_INDEX(index, ride_coaster->tracks.size());
        auto const* const segmentation = ride_coaster->tracks[index].segmentation();
        for (auto const* const section : segmentation->sections) {
            auto const* const overlap = section->most_overlapping_train;
            if (overlap == nullptr || overlap->train != ridden_train) {
                continue;
            }
            if (section->brake != nullptr && section->brake->active) {
                return true;
            }
            if (section->transport != nullptr && section->transport->direction != DeviceDirection::off) {
                return true;
            }
        }
    }
    return false;
}

void Ride::update_ride_vibration(ControllerVibration* vibration, NLTrain** ridden_train) {
    vibration->active = true;
    double velocity;
    if (train_velocity(&velocity)) {
        vibration->speed = static_cast<float>(velocity);
    }
    engine::Vector4<double> force;
    if (g_force(force)) {
        vibration->vertical_force = static_cast<float>(force.y);
        vibration->lateral_force = static_cast<float>(force.x);
        vibration->longitudinal_force = static_cast<float>(force.z);
        vibration->track_acceleration = static_cast<float>(force.w);
    }
    *ridden_train = train();
    if (*ridden_train == nullptr) {
        vibration->on_active_section = false;
        return;
    }
    vibration->on_active_section = ride_on_active_section(*ridden_train);
}
bool Play::has_open_dialog() {
    if (debug_panel != nullptr && debug_panel->shown) {
        return true;
    }
    if (developer_panel == nullptr) {
        return false;
    }
    return developer_panel->shown;
}

bool Play::has_modal_overlay() {
    if (simulation_panel == nullptr) {
        return false;
    }
    return simulation_panel->shown;
}

void Play::set_application_active(engine::ApplicationActivation active) {
    if (active != engine::ApplicationActivation::activated || input_scope_active) {
        return;
    }
    if (!cursor_requested) {
        cursor_shown = false;
    }
    engine::gui::set_focus_view(nullptr, engine::gui::FocusReason::pointer);
}


bool TimeStatistics::limit_frame_rate(std::int32_t frames_per_second) {
    constexpr std::int32_t TIMESTAMP_COUNT = 10;
    constexpr auto MILLISECONDS_PER_SECOND = 1000.0f;
    if (frames_per_second == 0) {
        return false;
    }
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    frame_timestamps[static_cast<std::size_t>(frame_timestamp_index)] = now;
    auto samples = frame_timestamp_count;
    auto const advance_index = [this] {
        auto const next = frame_timestamp_index + 1;
        frame_timestamp_index = next == TIMESTAMP_COUNT ? 0 : next;
    };
    if (samples < TIMESTAMP_COUNT) {
        frame_timestamp_count = samples + 1;
        advance_index();
        if (samples < 1) {
            return false;
        }
    } else {
        advance_index();
        samples = samples - 1;
    }
    auto const index = frame_timestamp_index;
    auto const wanted = MILLISECONDS_PER_SECOND / static_cast<float>(static_cast<std::uint32_t>(frames_per_second));
    auto const newest = (index < 1 ? 9 : -1) + index;
    auto oldest = newest - samples;
    if (oldest < 0) {
        oldest = oldest + TIMESTAMP_COUNT;
    }
    auto const elapsed = frame_timestamps[static_cast<std::size_t>(newest)] - frame_timestamps[static_cast<std::size_t>(oldest)];
    auto const average = static_cast<float>(elapsed) / static_cast<float>(samples);
    auto const difference = wanted - average;
    auto const sleep = difference * 0.3f + frame_limit_sleep_milliseconds;
    auto const limited = std::fmin(sleep, MILLISECONDS_PER_SECOND);
    auto const stored = sleep > 0 ? limited : 0.0f;
    frame_limit_sleep_milliseconds = stored;
    if (stored > 1.0f) {
        engine::System::sleep(static_cast<std::uint32_t>(static_cast<std::int32_t>(std::floor(stored))));
    }
    return true;
}

void enqueue_pending_effect_callbacks(std::vector<engine::IntrusivePointer<engine::RefObject>>& callbacks) {
    if (callbacks.empty()) {
        return;
    }
    pending_effect_callbacks_lock.lock();
    pending_effect_callbacks.reserve(pending_effect_callbacks.size() + callbacks.size());
    for (auto& callback : callbacks) {
        pending_effect_callbacks.emplace_back(std::move(callback));
    }
    pending_effect_callbacks_lock.unlock();
    callbacks.clear();
}

void flush_pending_effect_callbacks() {
    pending_effect_callbacks_lock.lock();
    auto callbacks = std::move(pending_effect_callbacks);
    pending_effect_callbacks.clear();
    pending_effect_callbacks_lock.unlock();
    for (auto& callback : callbacks) {
        callback.reset();
    }
}

bool& cursor_hidden() {
    static bool hidden = false;
    return hidden;
}

void set_cursor_hidden(bool hidden) {
    if (cursor_hidden() == hidden) {
        return;
    }
    auto* const renderer = engine::Renderer::instance();
    cursor_hidden() = hidden;
    if (hidden) {
        renderer->hide_cursor();
        renderer->set_boolean(engine::RendererBoolean::relative_mouse, true);
        auto& keys = engine::gui::held_keys();
        for (std::int32_t const key : {'w', 'a', 's', 'd'}) {
            if (std::find(keys.begin(), keys.end(), key) == keys.end()) {
                keys.push_back(static_cast<std::uint8_t>(key));
            }
        }
        return;
    }
    renderer->set_boolean(engine::RendererBoolean::relative_mouse, false);
    renderer->show_cursor();
    auto& keys = engine::gui::held_keys();
    for (std::int32_t const key : {'w', 'a', 's', 'd'}) {
        if (auto const found = std::find(keys.begin(), keys.end(), key); found != keys.end()) {
            keys.erase(found);
        }
    }
}

void set_listener_train(NLTrain* train) {
    auto* const previous = listener_train;
    if (previous == train) {
        return;
    }
    if (previous != nullptr) {
        previous->set_onboard(false);
    }
    if (train != nullptr) {
        train->set_onboard(true);
    }
    listener_train = train;
}

void update_depth_of_field_parameters() {
    auto* const settings = mutable_settings();
    auto blur_radius = 0.0f;
    auto blur_falloff = 0.0f;
    auto near_distance = 0.0f;
    auto focus_near = 0.0f;
    auto focus_far = 0.0f;
    if (settings->depth_of_field != 0 && engine::head_mounted_display() == nullptr && settings->depth_of_field_intensity > 0) {
        auto intensity = settings->depth_of_field_intensity;
        auto distance = 0.0f;
        auto enabled = true;
        if (settings->depth_of_field_manual_mode) {
            auto const manual = engine::unit_clamped(settings->depth_of_field_manual_distance);
            auto const cubed = std::pow(manual, 3.0f);
            distance = (1.0f - cubed) * 0.2f + cubed * 150.0f;
            enabled = distance != 0;
        } else {
            distance = depth_of_field_distance;
            enabled = distance != 0;
        }
        if (enabled) {
            auto const scaled_blur = intensity * 0.057f;
            intensity = intensity * 0.035f;
            auto const blur_limit = scaled_blur * std::sqrt(distance / 100.0f);
            auto const blur_clamped = blur_limit < scaled_blur ? blur_limit : scaled_blur;
            blur_radius = blur_limit > 0 ? blur_clamped : 0.0f;
            auto const near_scale = std::sin(engine::clamped(distance / FOCUS_SINE_DIVISOR, 0.0f, std::numbers::pi_v<float> / 2));
            near_distance = near_scale * FOCUS_SINE_DIVISOR;
            auto const far_scale = std::cos(engine::clamped(distance * 0.125f * FOCUS_PI, 0.0f, FOCUS_PI));
            auto const falloff = engine::unit_clamped(far_scale * 0.5f + 0.5f);
            blur_falloff = intensity * falloff;
            auto const near_limited = near_distance < distance ? distance : near_distance;
            focus_near = distance * 0.1f + near_limited;
            focus_far = distance * 2.0f + focus_near;
        }
    }
    auto& parameters = engine::DepthOfFieldParameters::instance();
    parameters.blur_radius = blur_radius;
    parameters.near_distance = near_distance;
    parameters.blur_falloff = blur_falloff;
    parameters.focus_near = focus_near;
    parameters.focus_far = focus_far;
}

void Play::update_frame() {
    auto* const time_service = &engine::engine_time();
    auto* const views = play_views_instance();
    simulation_paused_flag = paused;
    for (auto& state : command_states) {
        state.triggered = false;
    }
    if (mutable_settings()->auto_switch_nearest_ride != 0) {
        auto const timer = static_cast<float>(static_cast<double>(ride_switch_timer) - time_service->frame_duration);
        ride_switch_timer = timer;
        if (timer <= 0) {
            switch_to_nearest_ride();
            ride_switch_timer = 1.03f;
        }
    }
    auto* const ride = current_ride();
    auto* const vibration = controller_vibration_instance.get();
    auto const fly_by_view = views->is_fly_by_view();
    NLTrain* listener = nullptr;
    auto const ride_view_active = ride != nullptr && ride->valid && views->is_ride_view();
    if (ride_view_active) {
        ride->update_ride_vibration(vibration, &listener);
    } else {
        vibration->reset();
        if (ride != nullptr && fly_by_view) {
            if (auto* const train = ride->train(); train != nullptr) {
                auto const position = views->camera_setup.head_position;
                if (train->squared_distance_to_bogies(position) < 25.0f) {
                    listener = train;
                }
            }
        }
    }
    set_listener_train(listener);
    controller_vibration_instance->apply(paused);
    flush_pending_effect_callbacks();
    if (head_mounted_hint_shown) {
        flush_telemetry_commands();
    }
    std::int32_t expected = 0;
    std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
}

void Play::update() {
    ++update_counter;
    if (screen_fade_enabled()) {
        screen_fade_level() = 1.0f;
    }
    auto* const time_service = &engine::engine_time();
    auto* const display = engine::head_mounted_display();
    if (turn_gesture->turn_pending != PlayTurnState::idle) {
        update_turn_gesture(static_cast<float>(time_service->frame_duration));
    }
    auto const seconds = static_cast<float>(time_service->frame_duration);
    for (;;) {
        auto* const event = events.current.get();
        if (event == nullptr || !event->update(seconds)) {
            break;
        }
        auto const continue_next = event->continue_next;
        events.current = std::move(event->next);
        if (!continue_next) {
            break;
        }
    }
    auto* const window = ride_control_panel.get();
    if (window != nullptr && window->shown && !window->fading_out) {
        auto const index = current_ride_index;
        if (index >= 0 && static_cast<std::size_t>(index) < rides.size()) {
            auto* const ride = rides[static_cast<std::size_t>(index)].get();
            auto const total = static_cast<std::uint32_t>(ride->controls.size());
            if (static_cast<std::int32_t>(total) >= 1) {
                auto* events = &this->events;
                auto const time = frame_start_milliseconds;
                for (std::uint64_t position = 0; position != total; ++position) {
                    ASSERT_VECTOR_INDEX(position, ride->controls.size());
                    auto* const object = ride->controls[position].get();
                    auto const previous_active = object->active;
                    object->active = false;
                    object->update(time, &events);
                    object->active = previous_active;
                }
            }
        }
    }
    if (std::atomic_ref{hot_reload_pending}.load(std::memory_order_acquire)) {
        std::atomic_ref{hot_reload_pending}.store(false, std::memory_order_release);
        for (auto const& ride : rides) {
            auto* const coaster = ride->coaster.get();
            if (coaster == nullptr || !coaster->scripts_restart_requested) {
                continue;
            }
            engine::JobState job;
            coaster->update_mutex.lock();
            coaster->restart_scripts(&job, &script_runner);
            coaster->update_mutex.unlock();
            ride->reset_view();
        }
    }
    auto const first_window = simulation_panel != nullptr && simulation_panel->shown;
    auto const second_window = debug_panel != nullptr && debug_panel->shown;
    auto const third_window = developer_panel != nullptr && developer_panel->shown;
    if (first_window || second_window || third_window) {
        engine::FrameStatistics statistics;
        engine::collect_frame_statistics(&statistics);
        update_statistics_windows(&statistics, time_service, first_window, second_window, third_window);
    }
    if (weather_panel != nullptr && weather_panel->shown) {
        update_weather_panel();
    }
    if (display != nullptr) {
        depth_of_field_distance = 0;
        update_depth_of_field_parameters();
        auto* const settings = mutable_settings();
        if (settings->vr_vignette_size == 0) {
            engine::set_fade_amount(0.0f);
        } else {
            auto const difference = fade_level - engine::fade_amount;
            auto const acceleration = !(difference >= 0) ? fade_acceleration_down : fade_acceleration_up;
            auto const accelerated = difference * seconds;
            auto const follow = difference * fade_follow_gain;
            auto const velocity = accelerated * acceleration + fade_velocity;
            auto const limit = fade_velocity_limit;
            auto const limited = velocity >= limit ? limit : velocity;
            auto const clamped = !(velocity <= -limit) ? limited : -limit;
            fade_velocity = clamped;
            engine::set_fade_amount(follow + clamped);
        }
    } else {
        auto* const settings = mutable_settings();
        auto focus = 0.0f;
        if (settings->depth_of_field != 0 && settings->depth_of_field_intensity > 0 && target_view_distance > 0) {
            auto const target = target_view_distance;
            auto step = time_service->frame_duration;
            if (Main::instance()->video_export != nullptr) {
                step = step * static_cast<double>(time_service->time_factor);
            }
            auto const step_seconds = static_cast<float>(step);
            auto const current = depth_of_field_distance;
            auto const difference = target - current;
            auto velocity = difference * step_seconds + depth_of_field_velocity;
            depth_of_field_velocity = velocity;
            velocity = difference * 8.0f + velocity;
            focus = velocity * step_seconds + current;
            auto const overshoot = difference < 0 ? focus < target : difference > 0 && focus > target;
            if (overshoot) {
                depth_of_field_velocity = 0;
                focus = target;
            }
        }
        depth_of_field_distance = focus;
        update_depth_of_field_parameters();
    }
    if (ride_hint_countdown != 0) {
        ride_hint_countdown = ride_hint_countdown - 1;
        if (ride_hint_countdown == 0) {
            show_ride_hint();
        }
    }
    if (auto* const views = play_views_instance(); views != nullptr) {
        if (views->is_fly_view() || views->is_walk_view()) {
            update_free_view(views);
        } else if (views->is_external_ride_view() && views->has_view_transition_pending()) {
            views->apply_view_transition();
        }
    }
    if (!input_scope_active && !cursor_requested) {
        update_cursor_state();
    }
    auto const cursor_shown = this->cursor_shown;
    if (auto* const views = play_views_instance(); views != nullptr && views->ignore_input != cursor_shown) {
        views->ignore_input = cursor_shown;
    }
    if (cursor_shown == cursor_hidden()) {
        set_cursor_hidden(!cursor_shown);
    }
    if (head_mounted_mode() && gui_mouse_mode() != mouse_mode_menu) {
        set_gui_mouse_mode(!cursor_shown ?mouse_mode_hidden_cursor : mouse_mode_shown_cursor);
    }
}

void prepare_views(FrameAverager* averager, PlayViews* views, Play* play, engine::RenderFrameParameters* parameters,
                   engine::VirtualRealityDevice* display, bool updates_wind_sound) {
    averager->prepare_play_views(views, play, parameters, updates_wind_sound, display,
                                 &views->camera_setup,
                                 &views->perspective_view.view_state);
}

void Play::on_pre_paint_after_sync_compute_pre_camera(engine::RendererContext* context, engine::RenderFrameParameters* parameters) {
    auto* const time_service = &engine::engine_time();
    if (time_service->poster_rendering) {
        return;
    }
    auto* const views = play_views_instance();
    auto* const display = engine::head_mounted_display();
    if (display == nullptr && engine::frame_latency_mode() != engine::FrameLatencyMode::triple_buffered) {
        context->finish_frame();
    }
    profile_step(1);
    auto const fixed_duration = fixed_step_duration;
    if (fixed_duration == 0.0) {
        auto* const settings = mutable_settings();
        if (display == nullptr && settings->limit_frame_rate != 0) {
            TimeStatistics::instance()->limit_frame_rate(settings->limit_frame_rate_fps);
        }
        time_service->update(0.0, false, false, true);
    } else {
        time_service->update(fixed_duration, true, true, false);
    }
    profile_step(2);
    poll_input_activity();
    auto const frame_duration = time_service->frame_duration;
    auto const scaled_duration = frame_duration * static_cast<double>(time_service->time_factor);
    auto* const averager = FrameAverager::instance();
    auto* const runner = &script_runner;
    auto& script_queue = this->script_queue;
    if (scaled_duration == 0.0) {
        script_runner_begin(runner);
        prepare_scene_frame();
        prepare_views(averager, views, this, parameters, display, false);
        profile_step(PROFILE_VIEWS_STEP);
    } else {
        if (!paused) {
            auto const listener_seconds = static_cast<float>(frame_duration);
            if (listener_seconds > 0) {
                engine::video_stream_registry_mutex().acquire();
                auto& registry = engine::video_stream_registry();
                auto remaining = registry.size();
                while (remaining != 0) {
                    --remaining;
                    auto& entry = registry[remaining];
                    if (entry.stream != nullptr && !entry.removed) {
                        entry.stream->advance(listener_seconds);
                    }
                }
                engine::video_stream_registry_mutex().release();
            }
            profile_step(3);
        }
        script_runner_begin(runner);
        engine::ParallelOptions const options{.thread_count = engine::engine_thread_count, .priority = engine::parallel_priority()};
        std::int32_t step_count = 1;
        if (scaled_duration > MAXIMUM_STEP_DURATION) {
            auto const rounded_up = std::ceil(scaled_duration / MAXIMUM_STEP_DURATION);
            step_count = static_cast<std::int32_t>(rounded_up + (!(rounded_up >= 0) ? -0x1.ffffffffffffcp-2 : 0.5));
        }
        time_service->in_sub_step = true;
        auto any_step_ran = false;
        auto const frame_time = static_cast<float>(scaled_duration);
        for (std::int32_t step_index = 0; step_index < step_count; ++step_index) {
            time_service->set_sub_step(step_index, step_count);
            auto const step_time = time_service->step_duration;
            engine::TickEntityData const tick_data{
                .step_time = step_time,
                .frame_time = frame_time,
                .step_index = step_index,
                .step_count = step_count,
                .paused = paused,
                .first_step = step_index == 0,
                .last_step = step_index + 1 == step_count,
            };
            engine::tick_entities(tick_data);
            views->update_step(step_index, step_count, paused, time_service->real_step_duration, static_cast<float>(time_service->frame_duration));
            profile_step(5);
            if (paused) {
                profile_step(PROFILE_VIEWS_STEP);
                continue;
            }
            auto& coasters = coaster_update_order;
            std::sort(coasters.begin(), coasters.end(), [](engine::IntrusivePointer<NLCoaster> const& left, engine::IntrusivePointer<NLCoaster> const& right) {
                return left->update_duration > right->update_duration;
            });
            {
                CoasterUpdateJob const job{.time_step = step_time, .play = this};
                std::function<void(std::int32_t)> const body = [&job](std::int32_t index) {
                    job.run(index);
                };
                options.parallel_for_each(0, static_cast<std::int32_t>(coasters.size()), body);
            }
            park->update_station_synchronizer(step_time);
            for (auto const& ride : rides) {
                ride->update(step_time);
            }
            if (step_index == 0) {
                prepare_scene_frame();
            }
            prepare_views(averager, views, this, parameters, display, false);
            profile_step(PROFILE_VIEWS_STEP);
            for (auto const& coaster : coaster_update_order) {
                coaster->processed_event_count = coaster->events.size();
#ifdef EXTENSION
                lua::dispatch_coaster_events(coaster.get());
#endif
            }
            script_runner_flush(runner, script_queue);
            for (auto const& coaster : coaster_update_order) {
                if (coaster->processed_event_count != 0) {
                    coaster->discard_processed_events();
                }
            }
            script_runner_run(runner, script_queue, script_run_flag, nullptr, ScriptRunSelection::every_sub_step, 0);
            profile_step(PROFILE_SCRIPT_STEP);
            any_step_ran = true;
            profile_step(PROFILE_VIEWS_STEP);
        }
        if (!paused) {
            time_service->set_sub_step(0, 1);
            script_runner_run(runner, script_queue, script_run_flag, nullptr, ScriptRunSelection::once_per_frame, 0);
            profile_step(PROFILE_SCRIPT_STEP);
        }
        time_service->in_sub_step = false;
        if (!any_step_ran) {
            prepare_scene_frame();
            prepare_views(averager, views, this, parameters, display, false);
            profile_step(PROFILE_VIEWS_STEP);
        }
    }
    update_pending_scene_object_instances(true, true);
    profile_step(PROFILE_DEFERRED_STEP);
    engine::process_deferred_updates();
    profile_step(PROFILE_FINISH_STEP);
    if (views->is_fly_view() || views->is_walk_view()) {
        views->walk_view.update_camera();
    }
    profile_step(PROFILE_VIEWS_STEP);
}

void Play::render_frame(engine::RenderFrameParameters* parameters) {
    auto const head_mounted = head_mounted_mode();
    profile_step(8);
    auto* const views = play_views_instance();
    if (views == nullptr) {
        return;
    }
    auto* const display = engine::head_mounted_display();
    auto* const time_service = &engine::engine_time();
    auto* const averager = FrameAverager::instance();
    auto const scaled_duration = time_service->frame_duration * static_cast<double>(time_service->time_factor);
    prepare_views(averager, views, this, parameters, display, true);
    if (turn_gesture->turn_pending != PlayTurnState::idle && play_views_instance() != nullptr && turn_gesture->turn_pending == PlayTurnState::aiming_teleport) {
        turn_gesture->apply(play_views_instance(), &views->camera_setup);
    }
    if (scaled_duration != 0.0) {
        for (auto const& coaster : coaster_update_order) {
            coaster->update_mutex.lock();
            coaster->update_scene_objects(&views->camera_setup);
            coaster->finish_scene_update();
            coaster->update_mutex.unlock();
        }
    }
    profile_step(10);
    auto* const runner = &script_runner;
    auto& script_queue = this->script_queue;
    runner->run_mode = ScriptRunMode::late_update;
    script_runner_run(runner, script_queue, script_run_flag, nullptr, ScriptRunSelection::late_update, 0);
    runner->run_mode = ScriptRunMode::next_frame;
    script_runner_end(runner, 0);
    profile_step(PROFILE_SCRIPT_STEP);
    if (time_service->paused == 0 && scaled_duration != 0.0) {
        update_engine_owned_object(*engine::engine_owned_instances, static_cast<float>(scaled_duration));
    }
    update_pending_scene_object_instances(true, true);
    profile_step(PROFILE_DEFERRED_STEP);
    engine::process_deferred_updates();
    profile_step(PROFILE_FINISH_STEP);
    if (initial_view_pending) {
        initial_view_pending = false;
        apply_initial_view(views);
    }
    auto* const park = this->park;
    auto* const environment = park->environment.get();
    auto* const weather = park->weather.get();
    float wind_azimuth;
    float wind_speed;
    float overcast;
    float cloud;
    float fog;
    if (weather != nullptr) {
        wind_azimuth = weather->wind_azimuth;
        wind_speed = weather->current_wind_speed();
        overcast = weather->current_overcast_intensity;
        cloud = weather->current_cloud_intensity;
        fog = fog_density_from_intensity(weather->current_fog_intensity);
    } else {
        wind_azimuth = environment->wind_azimuth;
        wind_speed = environment->wind_speed;
        overcast = environment->overcast_intensity;
        cloud = 0;
        fog = environment->fog_density;
    }
    auto const wind_ratio = 1.0 / wind_speed_from_beaufort(3.0) * static_cast<double>(wind_speed);
    auto const wind_radians = engine::radians(wind_azimuth);
    auto const sine = std::sin(wind_radians);
    auto const cosine = std::cos(wind_radians);
    auto movement_scale = scaled_duration;
    if (environment->dynamic_clouds != 0) {
        movement_scale = movement_scale * (weather != nullptr ? 0.30000001192092896 : 0.5);
    }
    auto const ratio = static_cast<float>(wind_ratio);
    auto const paused = this->paused;
    if (!paused) {
        auto const step = static_cast<float>(movement_scale);
        auto& offset = engine::wind_offset();
        auto const moved_x = sine * wind_speed * step;
        auto const moved_y = -cosine * wind_speed * step;
        offset = {.x = moved_x + offset.x, .y = moved_y + offset.y};
    }
    auto const secondary = ratio * WIND_SECONDARY_SCALE;
    engine::wind_secondary_direction() = {.x = secondary * -sine, .y = cosine * secondary};
    engine::wind_direction() = {.x = (WIND_PRIMARY_BASE + WIND_SECONDARY_SCALE * std::fabs(sine)) * ratio,
                              .y = (WIND_PRIMARY_BASE + WIND_SECONDARY_SCALE * std::fabs(cosine)) * ratio};
    engine::wind_speed() = ratio;
    if (auto* const day_sim = park->day_sim.get(); day_sim != nullptr) {
        day_sim->overcast_intensity = overcast;
        day_sim->cloud_intensity = cloud;
        day_sim->fog_density = fog;
    }
    auto comfort_fade = 0.0f;
    if (head_mounted && mutable_settings()->vr_vignette_size != 0) {
        auto const speed = std::fabs(std::sqrt(views->camera_velocity.z * views->camera_velocity.z +
                                               (views->camera_velocity.x * views->camera_velocity.x + views->camera_velocity.y * views->camera_velocity.y)));
        auto const comfort = mutable_settings()->vr_comfort2;
        auto const inverse = 1.0f - comfort;
        auto const exponent = inverse * COMFORT_EXPONENT + comfort * COMFORT_EXPONENT;
        auto const factor = inverse * 0.02f + comfort * 0.1f;
        comfort_fade = engine::unit_clamped(std::pow(factor * speed, exponent));
    }
    fade_level = comfort_fade;
    engine::update_wind_animation(paused);
}

void Play::update_weather_panel() {
    auto const previous_guard = slider_update_guard;
    slider_update_guard = true;
    auto* const weather_manager = park->weather.get();
    if (weather_manager == nullptr) {
        slider_update_guard = previous_guard;
        return;
    }
    auto* const environment = park->environment.get();
    auto* const window = weather_panel.get();
    auto const rain = window->find_view("rainintensity.slider");
    if (rain.get() != nullptr) {
        rain->set_numeric_value(static_cast<double>(weather_manager->rain_intensity));
    }
    auto const snow = window->find_view("snowintensity.slider");
    if (snow.get() != nullptr) {
        snow->set_numeric_value(static_cast<double>(weather_manager->snow_intensity));
    }
    auto const fog = window->find_view("fogintensity.slider");
    if (fog.get() != nullptr) {
        auto const density = fog_density_from_intensity(weather_manager->fog_intensity);
        fog->set_numeric_value(fog_slider_value(static_cast<double>(density)));
    }
    auto const wind = window->find_view("windintensity.slider");
    if (wind.get() != nullptr) {
        wind->set_numeric_value(static_cast<double>(weather_manager->wind_intensity));
    }
    auto const overcast = window->find_view("overcast.slider");
    if (overcast.get() != nullptr) {
        overcast->set_enabled(environment->dynamic_sky != 0);
        overcast->set_numeric_value(static_cast<double>(weather_manager->overcast_intensity));
    }
    auto const cloud = window->find_view("cloud.slider");
    if (cloud.get() != nullptr) {
        cloud->set_enabled(environment->dynamic_clouds != 0);
        cloud->set_numeric_value(static_cast<double>(weather_manager->cloud_intensity));
    }
    auto const thunder = window->find_view("thunder.slider");
    if (thunder.get() != nullptr) {
        thunder->set_numeric_value(static_cast<double>(weather_manager->thunder_intensity));
    }
    auto const time_of_day = window->find_view("timeofday.slider");
    if (time_of_day.get() != nullptr) {
        auto* const day_sim = park->day_sim.get();
        if (day_sim != nullptr) {
            time_of_day->set_numeric_value(static_cast<double>(day_sim->time_of_day));
        }
        time_of_day->set_enabled(day_sim != nullptr);
    }
    slider_update_guard = previous_guard;
}

void ControllerVibration::apply(bool paused) const {
    constexpr auto WEAK_MOTOR_FRACTION = 0.1f;
    constexpr auto VERTICAL_CALM_LIMIT = 0.5f;
    if (!controller_input_active) {
        return;
    }
    auto const* const settings = mutable_settings();
    if (!settings->xinput_vibration_effects) {
        return;
    }
    auto strong_motor = 0.0f;
    auto weak_motor = 0.0f;
    if (active && !paused) {
        auto const strength = settings->xinput_vibration_effects_strength;
        auto const remaining = 1.0f - strength;
        auto const vertical = vertical_force;
        auto weak_level = std::pow(std::fabs(speed), 0.7f);
        auto acceleration_level = 0.0f;
        if (on_active_section) {
            acceleration_level = std::fabs(track_acceleration) * 0.4f + 0.0f;
        }
        auto const strong_scale = remaining * 0.4f + strength;
        auto const weak_scale = remaining * WEAK_MOTOR_FRACTION + strength;
        weak_level = weak_level * WEAK_MOTOR_FRACTION + 0.0f;
        auto const base = std::fabs(lateral_force) * 0.15f + acceleration_level;
        auto const lowered = vertical * -0.4f + base;
        auto const negative_adjusted = vertical < 0.0f ? lowered : base;
        auto const raised = (vertical - 1.0f) * 0.1f + base;
        auto strong_level = !(vertical > 1.0f) ? negative_adjusted : raised;
        if (vertical > -VERTICAL_CALM_LIMIT && vertical < VERTICAL_CALM_LIMIT) {
            auto const doubled = std::fabs(vertical) + std::fabs(vertical);
            weak_level = weak_level * ((1.0f - doubled) * 0.7f + doubled);
        }
        auto const strong_clamped = strong_level > 0.0f ? std::fmin(strong_level, 1.0f) : 0.0f;
        auto const weak_clamped = weak_level > 0.0f ? std::fmin(weak_level, 1.0f) : 0.0f;
        auto const strong_product = strong_scale * strong_clamped;
        auto weak_product = weak_scale * weak_clamped;
        if (weak_product < 0.1f) {
            weak_product = 0.0f;
        }
        strong_motor = strong_product > 0.0f ? std::fmin(strong_product, 1.0f) : 0.0f;
        weak_motor = weak_product > 0.0f ? std::fmin(weak_product, 1.0f) : 0.0f;
    }
    input_activity();
    set_controller_vibration(strong_motor, weak_motor);
}

void NLCoaster::finish_scene_update() {
    if (intern_refresh_pending) {
        build_train_edit_objects();
    }
}

}
