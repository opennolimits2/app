#include "engine/engine_initialization.hpp"
#include "engine/nlvm/virtual_machine.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "nolimits/play_session.hpp"

#include "engine/allege.hpp"
#include "engine/entity_notifications.hpp"
#include "engine/exposure.hpp"
#include "engine/file_path.hpp"
#include "engine/graphics_flush.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/nlvm/vm_state.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/time_service.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/load_timer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/station_synchronizer.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/play_event.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/bitmap_cache.hpp"
#include "nolimits/play_lifecycle.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/script_runner.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/sound_mute.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <stdexcept>
#include <utility>
#include <vector>

#ifdef EXTENSION
#include "nolimits/lua/lua_scripts.hpp"
#endif

namespace nolimits {
namespace {
constexpr std::array<char const*, 40> CONTROL_PANEL_BITMAP_NAMES = {
    "button1_blue_off_down.png",   "button1_blue_off_up.png",    "button1_blue_on_down.png",    "button1_blue_on_up.png",
    "button1_red_off_down.png",    "button1_red_off_up.png",     "button1_red_on_down.png",     "button1_red_on_up.png",
    "button1_green_off_down.png",  "button1_green_off_up.png",   "button1_green_on_down.png",   "button1_green_on_up.png",
    "button1_orange_off_down.png", "button1_orange_off_up.png",  "button1_orange_on_down.png",  "button1_orange_on_up.png",
    "button2_red_off_down.png",    "button2_red_off_up.png",     "button2_red_on_down.png",     "button2_red_on_up.png",
    "button3_orange_off_down.png", "button3_orange_off_up.png",  "button3_orange_on_down.png",  "button3_orange_on_up.png",
    "lamp1_orange_on.png",         "lamp1_orange_off.png",       "switch1_0deg.png",            "switch1_22_5deg.png",
    "switch1_45deg.png",           "switch1_67_5deg.png",        "switch1_90deg.png",           "switch1_112_5deg.png",
    "switch1_135deg.png",          "switch1_225deg.png",         "switch1_247_5deg.png",        "switch1_270deg.png",
    "switch1_292_5deg.png",        "switch1_315deg.png",         "switch1_337_5deg.png",        "key_in_state3.png",
};

constexpr std::uint32_t MAXIMUM_SAMPLE_MILLISECONDS = 200;
constexpr std::uint64_t SCRIPT_RUN_STEP_TOTAL = 2;
constexpr std::int32_t SCRIPT_OWNER_INDEX = -1;
constexpr std::uint8_t gui_mouse_mode_system = 4;
constexpr std::int32_t gui_mouse_mode_hidden_cursor = 3;
constexpr std::int32_t gui_mouse_mode_visible_cursor = 2;

}

void Play::apply_play_time_service() const {
    auto* const time_service = &engine::engine_time();
    time_service->reset();
    time_service->set_maximum_frame_duration(0.2);
    time_service->maximum_sample_milliseconds = MAXIMUM_SAMPLE_MILLISECONDS;
    time_service->time_factor = 1.0f;
    time_service->paused = paused;
}

void Park::build_station_synchronizer(engine::JobState*) {
    station_synchronizer.reset();
    station_synchronizer = std::make_unique<StationSynchronizer>();
    for (auto const& coaster : coasters) {
        auto const& stations = coaster->stations;
        for (auto station = stations.begin(); station != stations.end(); ++station) {
            station_synchronizer->add_section(station->section);
        }
    }
    station_synchronizer->link_groups();
}

void BitmapCache::load_cached_bitmap(engine::JobState* job, engine::FilePath const* path, bool fix_alpha) {
    engine::IntrusivePointer<engine::RefObject> const bitmap =
        cached_bitmap(job, path, fix_alpha);
}

engine::nlvm::ClassName& script_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Script", .length = 26});
    return name;
}

engine::nlvm::MethodReference& script_run_method() {
    static engine::nlvm::MethodReference method("run", "()V");
    return method;
}

void start_environment_scripts(std::vector<engine::IntrusivePointer<engine::nlvm::VMState>>* states) {
    for (auto const& entry : *states) {
        auto* const state = entry.get();
        auto& mutex = state->virtual_machine->run_mutex;
        mutex.lock();
        state->begin_call(&script_class_name(), &script_run_method());
        mutex.unlock();
    }
}

void Play::precache_control_panel_bitmaps(engine::JobState* job) {
    engine::FilePath const directory("base:data/coaster/controlpanel/rendered");
    engine::FilePath path;
    auto step = job->begin_progress_step(0x29);
    step.set(1, nullptr);
    auto* const cache = control_panel_bitmap_cache.get();
    {
        engine::FilePath const background("base:data/coaster/controlpanel/brushedmetal1.png");
        cache->load_cached_bitmap(job, &background, false);
    }
    for (auto const* name : CONTROL_PANEL_BITMAP_NAMES) {
        step.set(1, nullptr);
        path.assign(directory);
        path.append_component(name);
        control_panel_bitmap_cache->load_cached_bitmap(job, &path, true);
    }
}

void script_runner_start_scripts(ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue) {
    runner->mutex.lock();
    queue = runner->scripts;
    runner->mutex.unlock();
    for (auto const& script : queue) {
        script->run_mutex.lock();
        script->start_script();
        script->run_mutex.unlock();
    }
    queue.clear();
}

bool script_runner_request_stop(ScriptRunner* runner, std::vector<engine::IntrusivePointer<engine::nlvm::VirtualMachine>>& queue) {
    runner->mutex.lock();
    queue = runner->scripts;
    runner->mutex.unlock();
    auto stopped = false;
    for (std::size_t index = 0; index != queue.size() && !stopped; ++index) {
        auto* const script = queue[index].get();
        script->run_mutex.lock();
        stopped = script->has_active_state() || stopped;
        script->run_mutex.unlock();
    }
    queue.clear();
    return stopped;
}

void mark_reflection_cube_map_outdated() {
    if (auto helper = engine::reflection_cube_map_helper().lock(); helper != nullptr) {
        helper->up_to_date = false;
    }
}

void Play::apply_cursor_state() {
    auto const shown = cursor_shown;
    if (auto* const views = play_views_instance(); views != nullptr) {
        views->ignore_input = shown != 0;
    }
    if ((shown != 0) == cursor_hidden()) {
        set_cursor_hidden(shown == 0);
    }
    if (head_mounted_mode() && gui_mouse_mode() != static_cast<std::int8_t>(gui_mouse_mode_system)) {
        set_gui_mouse_mode(static_cast<std::uint8_t>(shown == 0 ? gui_mouse_mode_hidden_cursor : gui_mouse_mode_visible_cursor));
    }
}

void Play::reset_timing() {
    paused = false;
    apply_play_time_service();
    engine::notify_entities_play_end();
    engine::reset_exposure_adaptation();
    mark_reflection_cube_map_outdated();
}

void Play::enter(engine::JobState& job) {
    auto const head_mounted = head_mounted_mode();
    if (head_mounted) {
        Main::instance()->apply_head_mounted_display_state(true);
    }
    LoadTimer timer("startup", true, engine::LogLevel::notice);
    auto step = job.begin_progress_step(100);
    step.set(1, nullptr);
    auto* const park = this->park;
    SoundMuteScope sound_mute;
    cursor_requested = false;
    cursor_shown = false;
    input_scope_active = false;
    auto& saved_flag = engine::gui::head_mounted_gui_pending_storage;
    saved_application_flag = std::exchange(saved_flag, true);
    update_counter = 0;
    for (auto& state : command_states) {
        state.value = 0;
        state.held = false;
        state.triggered = false;
    }
    exit_request = PlayExitRequest::none;
    controller_look_residual_y = 0;
    fade_level = 0;
    stick_left_active = false;
    stick_right_active = false;
    stick_forward_active = false;
    stick_backward_active = false;
    if (Main::instance()->has_loading_preview()) {
        job.set_progress_fade(1.0f);
    }
    nearest_script_camera.reset();
    play_views_instance()->reset();
    auto const cursor_shown = this->cursor_shown;
    if (auto* const views = play_views_instance(); views != nullptr) {
        views->ignore_input = cursor_shown;
    }
    if (cursor_shown == cursor_hidden()) {
        set_cursor_hidden(!cursor_shown);
    }
    if (head_mounted_mode() && gui_mouse_mode() != static_cast<std::int8_t>(gui_mouse_mode_system)) {
        set_gui_mouse_mode(static_cast<std::uint8_t>(!cursor_shown ? gui_mouse_mode_hidden_cursor : gui_mouse_mode_visible_cursor));
    }
    apply_play_time_service();
    engine::notify_entities_play_begin();
    engine::reset_exposure_adaptation();
    engine::engine_time().mode = engine::TimeServiceMode::running;
    for (auto const& coaster : park->coasters) {
        coaster->saved_tracks_changes = coaster->tracks_changes;
        coaster->tracks_changes = false;
        coaster->process_track_changes();
    }
    script_runner.run_mode = ScriptRunMode::next_frame;
    step.set(9, "Flush to Graphics Card");
    engine::flush_graphics_resources(&job);
    step.set(5, "Creating Environment Scripts");
    auto* const runner = &script_runner;
    park->environment->scripts.create_environment_scripts(&job, runner, &environment_scripts, nullptr, false, SCRIPT_OWNER_INDEX);
    start_environment_scripts(&environment_scripts);
    step.set(10, "Creating Background Object Scripts");
    if (auto const count = park->background_scene_objects.size(); count != 0) {
        auto inner = job.begin_progress_step(count);
        for (std::size_t index = 0; index != count; ++index) {
            inner.set(1, nullptr);
            auto* const instance = park->background_scene_objects[index].get();
            instance->create_scene_object_scripts(&job, runner, SCRIPT_OWNER_INDEX);
            instance->start_scene_object_scripts();
        }
    }
    step.set(0x2d, "Creating Scene Object Scripts");
    if (auto const count = static_cast<std::uint32_t>(park->scene_object_instances.size()); count != 0) {
        auto inner = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(count))));
        for (std::int64_t index = 0; static_cast<std::int32_t>(count) >= 1 && index != static_cast<std::int64_t>(count); ++index) {
            inner.set(1, nullptr);
            auto const& instances = park->scene_object_instances;
            ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), instances.size());
            auto* const instance = instances[index].get();
            instance->create_scene_object_scripts(&job, runner, SCRIPT_OWNER_INDEX);
            instance->start_scene_object_scripts();
        }
    }
    step.set(10, "Creating Scene Object Scripts");
    if (auto const count = park->coaster_scene_object_instances.size(); count != 0) {
        auto inner = job.begin_progress_step(count);
        for (std::size_t index = 0; index != count; ++index) {
            inner.set(1, nullptr);
            auto const& instances = park->coaster_scene_object_instances;
            ASSERT_VECTOR_INDEX(index, instances.size());
            auto* const instance = instances[index].get();
            instance->create_scene_object_scripts(&job, runner, SCRIPT_OWNER_INDEX);
            instance->start_scene_object_scripts();
        }
    }
    step.set(8, "Creating Coaster Scripts");
    auto const coaster_count = static_cast<std::int32_t>(park->coasters.size());
    coaster_update_order.clear();
    coaster_update_order.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(coaster_count)));
    Device::coasters_started() = false;
    if (coaster_count != 0) {
        auto inner = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(coaster_count)));
        for (std::int32_t index = 0; index != coaster_count; ++index) {
            inner.set(1, nullptr);
            auto const coaster = park->retain_coaster(index);
            if (coaster->start(&job, runner)) {
                if (static_cast<std::int32_t>(coaster->trains.size()) >= 1) {
                    rides.push_back(std::make_unique<Ride>(coaster.get(), static_cast<std::uint32_t>(rides.size())));
                }
                coaster_update_order.push_back(coaster);
            } else {
                auto const& name = coaster->name();
                job.add_message_formatted("Cannot startup coaster '%s' because of errors. It will be ignored in the Ride List Panel.", name.c_str());
            }
        }
    }
    Device::coasters_started() = true;
    step.set(1, nullptr);
    park->build_station_synchronizer(&job);
    if (!rides.empty()) {
        current_ride_index = 0;
        auto const ride_count = rides.size();
        for (std::size_t index = 0; index != ride_count; ++index) {
            rides[index]->active = index == 0;
        }
    }
    step.set(1, "Load Footstep Sounds");
    load_missing_foot_step_sounds(&job);
    step.set(5, "Starting Scripts");
    script_runner_start_scripts(runner, script_queue);
    {
        auto inner = job.begin_progress_step(SCRIPT_RUN_STEP_TOTAL);
        inner.set(1, nullptr);
        script_runner_run(runner, script_queue, 0, &job, ScriptRunSelection::all, 1);
    }
    script_runner.run_mode = ScriptRunMode::late_init;
    {
        auto inner = job.begin_progress_step(SCRIPT_RUN_STEP_TOTAL);
        inner.set(1, nullptr);
        script_runner_run(runner, script_queue, 0, &job, ScriptRunSelection::all, 1);
    }
    script_runner.run_mode = ScriptRunMode::next_frame;
    step.set(5, "Precaching");
    precache_control_panel_bitmaps(&job);
    job.close_progress();
    if (head_mounted) {
        Main::instance()->apply_head_mounted_display_state(false);
    }
    update_park_start_view(park);
    initial_view_pending = true;
    running = true;
    if (telemetry_server_enabled() &&!head_mounted_hint_shown) {
        head_mounted_hint_shown = true;
        start_telemetry_play_session();
    }
    input_enabled = {.movement = true, .action_menu = true};
    timer.level = engine::LogLevel::detail;
}

void Play::leave() {
    engine::JobState job;
    auto remaining = 10000.0f;
    while (events.current != nullptr) {
        auto const step_seconds = std::fmin(remaining, 0.001f);
        auto* event = events.current.get();
        for (;;) {
            if (!event->update(step_seconds)) {
                break;
            }
            auto const continue_next = event->continue_next;
            events.current = std::move(event->next);
            if (!continue_next) {
                break;
            }
            event = events.current.get();
            if (event == nullptr) {
                break;
            }
        }
        remaining -= step_seconds;
        if (!(remaining > 0.0f)) {
            break;
        }
    }
    engine::gui::head_mounted_gui_pending_storage = saved_application_flag;
    input_enabled = {};
    if (head_mounted_hint_shown) {
        head_mounted_hint_shown = false;
        stop_telemetry_play_session();
    }
    running = false;
    nearest_script_camera.reset();
    auto* const runner = &script_runner;
    auto& queue = script_queue;
    if (script_runner_request_stop(runner, queue)) {
        engine::log_notice("Waiting for scripts to finish...\n");
    }
    runner->run_mode = ScriptRunMode::exit;
    while (script_runner_run(runner, queue, 0, nullptr, ScriptRunSelection::all, 0)) {
        engine::log_notice("Waiting for scripts to finish...\n");
    }
    auto* const park = this->park;
    park->station_synchronizer.reset();
    if (auto const coaster_count = static_cast<std::int32_t>(park->coasters.size()); coaster_count >= 1) {
        for (auto index = static_cast<std::uint32_t>(coaster_count) + 1; index > 1; --index) {
            auto const coaster = park->retain_coaster(static_cast<std::int32_t>(index - 2));
            coaster->handle_crash();
        }
    }
    for (auto const& instance : park->scene_object_instances) {
        instance->stop_scene_object_scripts(&job, runner);
    }
    if (auto const count = park->coaster_scene_object_instances.size(); count != 0) {
        for (std::size_t index = 0; index != count; ++index) {
            auto const& instances = park->coaster_scene_object_instances;
            ASSERT_VECTOR_INDEX(index, instances.size());
            instances[index]->stop_scene_object_scripts(&job, runner);
        }
    }
    for (auto instance = park->background_scene_objects.begin(); instance != park->background_scene_objects.end(); ++instance) {
        (*instance)->stop_scene_object_scripts(&job, runner);
    }
    coaster_update_order.clear();
#ifdef EXTENSION
    lua::stop_all_scripts();
#endif
    runner->stop_environment_scripts(&environment_scripts);
    if (cursor_hidden()) {
        set_cursor_hidden(false);
    }
    play_views_instance()->release();
    simulation_panel.reset();
    debug_panel.reset();
    debug_panel_labels_set = false;
    developer_panel.reset();
    developer_panel_labels_set = false;
    weather_panel.reset();
    quick_help_window.reset();
    ride_list_panel.reset();
    controller_mapping_panel.reset();
    controller_mapping_overview_panel.reset();
    if (ride_control_panel != nullptr) {
        mutable_settings()->ride_panel_alpha = ride_control_panel->fade;
        if (ride_control_panel->shown && !ride_control_panel->fading_out) {
            ride_control_panel->hide();
        }
    }
    ride_control_panel.reset();
    view_panel.reset();
    rides.clear();
    if (park != nullptr) {
        for (auto const& coaster : park->coasters) {
            coaster->tracks_changes = coaster->saved_tracks_changes;
        }
    }
    release_all_foot_step_sounds();
    reset_timing();
    flush_pending_effect_callbacks();
    for (auto& state : command_states) {
        state.value = 0;
        state.held = false;
        state.triggered = false;
    }
    if (auto* const sound_layer = RCSoundLayer::instance(); sound_layer != nullptr) {
        engine::Matrix4x3rm<float> orientation;
        engine::Vector3<float> position;
        engine::Vector3<float> velocity;
        if (auto const* views = play_views_instance(); views != nullptr) {
            orientation = views->perspective_view.view_state.view;
            position = views->perspective_view.view_state.camera_position;
            velocity = views->camera_velocity;
        } else {
            orientation = engine::Matrix4x3rm<float>::identity();
            position = {};
            velocity = {};
        }
        sound_layer->commit(park, orientation, position, velocity, false, true, false, 0.0f);
        sound_layer->wait_for_commit();
    }
}
}
