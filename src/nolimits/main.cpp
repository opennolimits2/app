#include "nolimits/main.hpp"

#include "engine/abstract_input.hpp"
#include "engine/allege.hpp"
#include "engine/ambient_occlusion_helper.hpp"
#include "engine/background_job.hpp"
#include "engine/bitmap.hpp"
#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/chromatic_aberration.hpp"
#include "engine/color.hpp"
#include "engine/console_front_end.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/cube_map.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/exposure.hpp"
#include "engine/fatal_error.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/file_system_manager.hpp"
#include "engine/fog.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frame_render_helper.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/ground_fog_state.hpp"
#include "engine/gui/gui.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_modal.hpp"
#include "engine/gui/gui_parameters.hpp"
#include "engine/gui/gui_pointer_state.hpp"
#include "engine/gui/gui_skin.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/gui/image_map_view.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/gui/scroll_view.hpp"
#include "engine/hdr_helper.hpp"
#include "engine/intersection.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/light_render_lists.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_file_console_front_end.hpp"
#include "engine/log_function.hpp"
#include "engine/main_view.hpp"
#include "engine/material.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/matrix_state.hpp"
#include "engine/moving_object.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/octree.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/owned_entity_extra_data_slot.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/pixel_format.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/ray.hpp"
#include "engine/ray_intersection.hpp"
#include "engine/render_frame_parameters.hpp"
#include "engine/render_moving_object.hpp"
#include "engine/render_options.hpp"
#include "engine/render_pass_creation.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/render_targets.hpp"
#include "engine/shader.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_factory.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_context_acquisition.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/renderer_light_state.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/scalar_math.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/shader_source.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_file_av_stream.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/string_tools.hpp"
#include "engine/sun_entity.hpp"
#include "engine/system.hpp"
#include "engine/temp_memory.hpp"
#include "engine/text_format.hpp"
#include "engine/texture.hpp"
#include "engine/texture_rotation.hpp"
#include "engine/time_service.hpp"
#include "engine/utf8_path.hpp"
#include "engine/vector.hpp"
#include "engine/view_state.hpp"
#include "engine/water_render_helper.hpp"
#include "engine/wildcard.hpp"
#include "nolimits/application.hpp"
#include "nolimits/aspect_ratio.hpp"
#include "nolimits/avi_video_export.hpp"
#include "nolimits/background.hpp"
#include "nolimits/cache_file_manager.hpp"
#include "nolimits/caustics_manager.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/dynamic_day_sim.hpp"
#include "nolimits/dynamic_skybox_computation.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/editor_gizmo_mesh.hpp"
#include "nolimits/editor_window_helpers.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/frame_averager.hpp"
#include "nolimits/frame_services.hpp"
#include "nolimits/info_dialog.hpp"
#include "nolimits/input_activity.hpp"
#include "nolimits/interaction_object.hpp"
#include "nolimits/joined_text.hpp"
#include "nolimits/loading_preview_custom_texture_set.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_button.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/main_menu_holder.hpp"
#include "nolimits/main_render_view.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/main_window.hpp"
#include "nolimits/menu_overlay.hpp"
#include "nolimits/mov_video_export.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/occlusion_query_pool.hpp"
#include "nolimits/packages.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_browser.hpp"
#include "nolimits/park_environment.hpp"
#include "nolimits/park_loaded_listener.hpp"
#include "nolimits/park_loading.hpp"
#include "nolimits/park_owned_object.hpp"
#include "nolimits/park_preview_loader.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/particle_lighting.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_command.hpp"
#include "nolimits/play_frame.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/point_light_volume.hpp"
#include "nolimits/pointed_object.hpp"
#include "nolimits/rc_sound_layer.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/render_scene.hpp"
#include "nolimits/rendered_park.hpp"
#include "nolimits/renderer_objects.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/save_game_storage.hpp"
#include "nolimits/screenshot.hpp"
#include "nolimits/self_test.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/settings_command.hpp"
#include "nolimits/settings_command_list.hpp"
#include "nolimits/setup_dialog.hpp"
#include "nolimits/sky_reference.hpp"
#include "nolimits/sky_render.hpp"
#include "nolimits/software_occlusion_buffer_state.hpp"
#include "nolimits/sound_mute.hpp"
#include "nolimits/startup_parameters.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/user_interface.hpp"
#include "nolimits/various_types.hpp"
#include "nolimits/version.hpp"
#include "nolimits/video_export_encoder.hpp"
#include "nolimits/video_export_interface.hpp"
#include "nolimits/view_direction.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
bool routes_mouse_move_to_gui(ApplicationState state) {
    return state == ApplicationState::menu || state == ApplicationState::loading || state == ApplicationState::entering_play ||
           state == ApplicationState::dialog || state == ApplicationState::video_intro;
}

constexpr std::array<char const*, 3> UNSIGNED_INTEGER_SIZES = {" (uInt: 32)", " (uInt: 64)", " (uInt: other)"};
constexpr std::array<char const*, 3> RENDERER_ATTEMPTS = {"Trying OpenGL 3.3 or newer renderer...", "Trying D3D11 renderer...",
                                                           "Trying Vulkan renderer..."};

struct CompileFlagText {
    std::uint32_t bit = 0;
    char const* text = nullptr;
};

constexpr std::array<CompileFlagText, 9> ZLIB_COMPILE_FLAG_TEXTS = {{
    {.bit = 8, .text = " (DEBUG)"},
    {.bit = 9, .text = " (ASM)"},
    {.bit = 10, .text = " (ZLIB_WINAPI)"},
    {.bit = 12, .text = " (BUILDFIXED)"},
    {.bit = 13, .text = " (DYNAMIC_CRC_TABLE)"},
    {.bit = 16, .text = " (NO_GZCOMPRESS)"},
    {.bit = 17, .text = " (NO_GZIP)"},
    {.bit = 20, .text = " (PKZIP_BUG_WORKAROUND)"},
    {.bit = 21, .text = " (FASTEST)"},
}};

char const* type_size_text(std::uint32_t field, std::uint32_t unit, char const* thirty_two, char const* sixty_four, char const* other) {
    if (field == unit) {
        return thirty_two;
    }
    if (field == unit * 3) {
        return other;
    }
    if (field == unit * 2) {
        return sixty_four;
    }
    return nullptr;
}

void log_text(char const* text) {
    if (text == nullptr) {
        return;
    }
    engine::leveled_log()(engine::LogLevel::system, "%s", text);
}

void log_zlib_compile_flags(std::uint32_t flags) {
    auto const integer_size = flags & 3u;
    if (integer_size - 1 < UNSIGNED_INTEGER_SIZES.size()) {
        engine::leveled_log()(engine::LogLevel::system, "%s", UNSIGNED_INTEGER_SIZES[integer_size - 1]);
    }
    log_text(type_size_text(flags & 0xcu, 0x4u, " (uLong: 32)", " (uLong: 64)", " (uLong: other)"));
    log_text(type_size_text(flags & 0x30u, 0x10u, " (voidpf: 32)", " (voidpf: 64)", " (voidpf: other)"));
    log_text(type_size_text(flags & 0xc0u, 0x40u, " (z_off_t: 32)", " (z_off_t: 64)", " (z_off_t: other)"));
    for (auto const& flag : ZLIB_COMPILE_FLAG_TEXTS) {
        if (((flags >> flag.bit) & 1u) != 0) {
            engine::leveled_log()(engine::LogLevel::system, "%s", flag.text);
        }
    }
    engine::leveled_log()(engine::LogLevel::system, "%s", "\n");
}

void log_processor_configuration(std::uint32_t packages, std::uint32_t cores, std::uint32_t threads) {
    auto const signed_packages = static_cast<std::int32_t>(packages);
    auto const signed_cores = static_cast<std::int32_t>(cores);
    auto const signed_threads = static_cast<std::int32_t>(threads);
    if (signed_packages == 1 && signed_cores >= 1 && signed_threads >= 1) {
        if (cores == 1) {
            engine::log_at_level(engine::LogLevel::system)(threads > 1 ? "Single CPU with Hyper Threading detected\n" : "Single CPU detected\n");
            return;
        }
        engine::log_at_level(engine::LogLevel::system)(threads > cores ? "Single CPU with %d cores and Hyper Threading detected\n" : "Single CPU with %d cores detected\n", cores);
        return;
    }
    if (signed_packages > 1 && signed_cores >= 2 && signed_threads >= 2) {
        auto const cores_per_package = cores / packages;
        if (cores_per_package * packages == cores && threads % cores == 0) {
            engine::log_at_level(engine::LogLevel::system)(threads > cores ? "%d cpus with %d cores and hyper threading detected\n" : "%d cpus with %d cores detected\n",
                                  packages, cores_per_package);
            return;
        }
    }
    engine::leveled_log()(engine::LogLevel::system, "%s\n", "Unknown CPU configuration detected");
}

}

void Main::log_directory(char const* format, engine::FilePath const& directory, std::string& text) {
    directory.get_text(text);
    engine::log_at_level(engine::LogLevel::system)(format, text.c_str());
}

namespace {

std::uint8_t presentation_mouse_mode(std::uint8_t head_mounted_value) {
    if (head_mounted_mode()) {
        return head_mounted_value;
    }
    return static_cast<std::uint8_t>(stereo_mode());
}

std::int32_t pending_frames_for_anti_aliasing() {
    auto const* current_settings = settings();
    if (current_settings == nullptr) {
        return 1;
    }
    if (current_settings->fsaa == AntialiasingMode::taa_and_smaa) {
        return 5;
    }
    if (current_settings->fsaa == AntialiasingMode::smaa_temporal_2x) {
        return 2;
    }
    return 1;
}
}

void Main::release_loading_preview() {
    if (loading_preview_textures == nullptr) {
        return;
    }
    loading_preview_textures.reset();
    loading_image_missing = false;
    loading_image_fills_screen = false;
}

void Main::open_park(engine::FilePath const& path, bool paused) {
    if (engine::nested_event_loop_depth > 0) {
        return;
    }
    if (editor_instance != nullptr) {
        engine::JobState job;
        load_park(job, path);
        return;
    }
    leave_play();
    show_main_menu();
    start_play(&path, paused);
}

void Main::reenter_play(bool paused) {
    if (engine::nested_event_loop_depth > 0) {
        return;
    }
    if (Park::instance() == nullptr || application_state() != ApplicationState::play) {
        return;
    }
    leave_play();
    engine::JobState job;
    show_starting_up(job);
    enter_play(job, paused);
}

void Main::close_park() {
    if (engine::nested_event_loop_depth > 0) {
        return;
    }
    leave_play();
    play_from_editor = false;
    if (Park::instance() != nullptr) {
        engine::JobState job;
        unload_park(job);
    }
    show_main_menu();
}

void Main::finish_frame() {
    if (!main_loop_ready) {
        return;
    }
    finish_sound_frame();
    auto const state = application_state();
    if (state == ApplicationState::menu || state == ApplicationState::video_intro) {
        if (engine::head_mounted_display() != nullptr) {
            engine::Renderer::trigger_pending_frame();
        }
    } else if (state == ApplicationState::play) {
        Play::instance()->update_frame();
        play_redraw_requested = false;
    }
    if (recenter_hint_phase == RecenterHintPhase::requested) {
        recenter_hint_phase = RecenterHintPhase::delayed;
    } else if (recenter_hint_phase == RecenterHintPhase::delayed) {
        recenter_hint_phase = RecenterHintPhase::due;
    }
    redraw_requested = false;
    if (auto* averager = FrameAverager::instance(); averager != nullptr) {
        averager->compute_pre_or_post_camera_called = false;
    }
}

void finish_sound_frame() {
    if (sound_frame_pending) {
        sound_frame_pending = false;
        if (auto* sound_layer = RCSoundLayer::instance(); sound_layer != nullptr) {
            sound_layer->wait_for_commit();
        }
    }
    SoundMute::instance().update();
}

void Main::leave_play() {
    if (auto const state = application_state(); state != ApplicationState::entering_play && state != ApplicationState::play) {
        return;
    }
    engine::leveled_log()(engine::LogLevel::detail, "%s", "leavePlay\n");
    application_state() = ApplicationState::idle;
    if (video_export != nullptr) {
        stop_video_recording();
    }
    release_loading_preview();
    if (Play::instance() != nullptr) {
        Play::instance()->leave();
        Play::instance_owner().reset();
        engine::engine_time().mode = engine::TimeServiceMode::stopped;
        PointedObject::instance().release();
        redraw_requested = true;
        play_redraw_requested = false;
        engine::set_fade_amount(0.0f);
    }
    flush_main_command_queue(MainCommandQueue::instance());
    engine::Renderer::instance()->set_frame_latency_mode(engine::FrameLatencyMode::single_buffered);
    timedemo_statistics.reset();
}

void Main::show_main_menu() {
    application_state() = ApplicationState::idle;
    set_gui_mouse_mode(presentation_mouse_mode(2));
    release_loading_preview();
    auto const park_open = Park::instance() != nullptr;
    auto* window = main_gui();
    window->set_view_visible("nl2.main.close", park_open);
    if (!window->shown || window->fading_out) {
        window->show();
    }
    application_state() = ApplicationState::menu;
    engine::engine_time().mode = engine::TimeServiceMode::stopped;
    redraw_requested = true;
    if (Park::instance() == nullptr) {
        if (head_mounted_main_menu != nullptr) {
            head_mounted_main_menu->show();
        }
        show_menu_background();
    }
    if (head_mounted_mode()) {
        if (auto* display = engine::head_mounted_display(); display != nullptr && display->active) {
            display->set_active(false);
            if (gui_layout_pending) {
                gui_layout_pending = false;
                engine::gui::GuiLayout layout;
                engine::gui::Rect viewport;
                compute_gui_layout(&layout, &viewport);
                engine::gui::gui_parameters().apply_layout(&layout, &viewport);
            }
        }
        if (head_mounted_main_menu == nullptr) {
            engine::JobState job;
            head_mounted_main_menu = std::make_unique<MainMenuHolder>();
            head_mounted_main_menu->load(job);
            head_mounted_main_menu->show();
        }
        if (recenter_hint_phase == RecenterHintPhase::not_requested) {
            recenter_hint_phase = RecenterHintPhase::requested;
        }
    }
    auto const frames = pending_frames_for_anti_aliasing();
    if (main_view != nullptr) {
        main_view->reset_flags();
    }
    std::atomic_ref{engine::Renderer::pending_frames}.fetch_add(frames, std::memory_order_relaxed);
}

void Main::show_starting_up(engine::JobState& job) {
    if (job.progress_visible()) {
        return;
    }
    if (head_mounted_mode()) {
        if (auto* display = engine::head_mounted_display(); display != nullptr && !display->active) {
            display->set_active(true);
            if (!display->active) {
                gui_layout_pending = false;
            } else {
                auto const asynchronous = display->asynchronous;
                gui_layout_pending = asynchronous != engine::AsynchronousMode::synchronous;
                if (asynchronous != engine::AsynchronousMode::synchronous) {
                    engine::gui::GuiLayout layout;
                    engine::gui::Rect viewport;
                    compute_gui_layout(&layout, &viewport);
                    engine::gui::gui_parameters().apply_layout(&layout, &viewport);
                }
            }
        }
        set_gui_mouse_mode(4);
    }
    auto style = engine::JobStatusStyle::plain;
    if (auto const* park = Park::instance(); park != nullptr) {
        style = park->loading_panel_type == LoadingPanelPosition::bottom ? engine::JobStatusStyle::compact_lowered : engine::JobStatusStyle::compact;
    }
    engine::set_job_status(job, "Starting up...", style);
}

void Main::enter_play(engine::JobState& job, bool paused) {
    auto const state = application_state();
    if (state == ApplicationState::entering_play || state == ApplicationState::play) {
        return;
    }
    application_state() = ApplicationState::entering_play;
    auto* renderer = engine::Renderer::instance();
    renderer->hide_cursor();
    engine::leveled_log()(engine::LogLevel::detail, "%s", "enterPlay\n");
    auto* park = Park::instance();
    if (park == nullptr) {
        show_main_menu();
        renderer->show_cursor();
        return;
    }
    set_gui_mouse_mode(presentation_mouse_mode(4));
    park->prepare_for_play();
    if (park->day_sim != nullptr) {
        park->day_sim->fixed_date_and_time = false;
    }
    engine::gui::trim_released_textures(true);
    auto latency_mode = engine::FrameLatencyMode::triple_buffered;
    if (frame_latency_control_available() &&renderer->get_boolean(engine::RendererBoolean::amd_vendor)) {
        auto const window_mode = engine::window_fullscreen_mode();
        auto const fullscreen = window_mode == engine::FullscreenMode::exclusive || window_mode == engine::FullscreenMode::native;
        latency_mode = fullscreen ? engine::FrameLatencyMode::triple_buffered : engine::FrameLatencyMode::single_buffered;
    }
    renderer->set_frame_latency_mode(latency_mode);
    PointedObject::instance().release();
    Play::instance_owner() = std::make_unique<Play>(park, play_from_editor);
    auto* const play = Play::instance();
    play->enter(job);
    if (head_mounted_mode()) {
        set_gui_mouse_mode(3);
    }
    application_state() = ApplicationState::play;
    redraw_requested = true;
    play_redraw_requested = true;
    engine::Renderer::trigger_pending_frame();
    release_loading_preview();
    if (loading_view != nullptr) {
        loading_view->set_listener(nullptr);
        loading_view->hide();
        loading_view.reset();
    }
    if (paused) {
        Play::instance()->set_paused(true);
    }
    if (timedemo_statistics != nullptr) {
        if (status_window_visible()) {
            hide_status_window();
        }
        timedemo_statistics->start_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
        timedemo_statistics->start_nanoseconds = engine::System::profiling_clock_nanoseconds();
        auto* statistics = timedemo_statistics.get();
        statistics->frame_count = 0;
        statistics->frame_microseconds.clear();
        renderer->log_frame_statistics();
    }
    renderer->show_cursor();
}

void Main::on_key(engine::KeyCode key, std::int32_t scan_code, engine::KeyAction action) {
    switch (application_state()) {
    case ApplicationState::menu: {
        auto const consumed = gui_key_event(key, scan_code, action);
        if (action == engine::KeyAction::repeated || consumed) {
            return;
        }
        handle_shortcut_key(scan_code, action != engine::KeyAction::released);
        return;
    }
    case ApplicationState::editor:
        gui_key_event(key, scan_code, action);
        if (auto* editor = editor_instance.get(); editor != nullptr) {
            editor->key_event(static_cast<std::int32_t>(key), scan_code, static_cast<std::int32_t>(action));
        }
        return;
    case ApplicationState::play:
        if (taking_screenshot) {
            return;
        }
        Play::instance()->key_event(key, scan_code, action);
        return;
    case ApplicationState::dialog:
        gui_key_event(key, scan_code, action);
        return;
    default:
        return;
    }
}

void Main::on_character(std::uint32_t character) {
    gui_character_event(character);
}

void Main::on_mouse_move(engine::gui::Point const* position) {
    auto const state = application_state();
    if (routes_mouse_move_to_gui(state)) {
        gui_mouse_move_event(position);
    } else if (state == ApplicationState::editor) {
        editor_instance->mouse_move(position);
    } else {
        if (state != ApplicationState::play || timedemo_statistics != nullptr) {
            return;
        }
        Play::instance()->mouse_move(position);
        return;
    }
    auto* renderer = engine::Renderer::instance();
    if (renderer == nullptr || engine::window_fullscreen_mode() != engine::FullscreenMode::exclusive) {
        return;
    }
    if (renderer->get_cursor_hide_count() > 0) {
        return;
    }
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    if (now - last_mouse_move_milliseconds < 0x11) {
        return;
    }
    last_mouse_move_milliseconds = now;
    engine::Renderer::trigger_pending_frame();
}

void Main::on_relative_mouse_move(engine::gui::Point const* motion) {
    auto const state = application_state();
    if (state == ApplicationState::play) {
        if (timedemo_statistics != nullptr) {
            return;
        }
        Play::instance()->relative_mouse_move(motion);
        return;
    }
    if (state != ApplicationState::editor) {
        return;
    }
    editor_relative_mouse_move(editor_instance.get(), motion);
}

void Main::on_mouse_wheel(engine::gui::WheelMotion const* motion, engine::gui::Point const* position) {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr || (timedemo_statistics != nullptr && application_state() == ApplicationState::play)) {
        return;
    }
    state->send_mouse_wheel_event(motion, position);
}

void Main::on_gesture(std::int32_t type, engine::gui::GestureMotion const* motion) {
    auto* const state = engine::gui::GuiState::instance();
    if (state == nullptr || (timedemo_statistics != nullptr && application_state() == ApplicationState::play)) {
        return;
    }
    state->send_gesture_event(type, motion);
}

std::int64_t Main::filter_message(std::int64_t message) const {
    return message;
}

void Main::on_scene_event(engine::RendererContext* context, engine::ViewState const* view_state) {
    flush_pending_scene_objects(context);
    for (auto const& listener : unordered_object_registry()) {
        engine::GameObject* const object = listener.get();
        auto const index = object->select_level_of_detail(*view_state);
        if (index == -1) {
            continue;
        }
        object->render(view_state, index);
    }
}

bool Main::has_loading_preview() const {
    return loading_preview_textures != nullptr;
}

void Main::request_screenshot() {
    if (video_export != nullptr || screenshot_request != ScreenshotRequest::none) {
        return;
    }
    screenshot_request = ScreenshotRequest::screenshot;
}

void Main::request_poster_screenshot() {
    if (video_export != nullptr || screenshot_request != ScreenshotRequest::none) {
        return;
    }
    screenshot_request = ScreenshotRequest::cube_map;
}

void Main::on_scene_object_instance_added(engine::JobState*) const {}

void Main::notify_park_loaded(engine::JobState& job, Park* park) {
    auto* listener = context->park_loaded_listener.get();
    if (listener == nullptr) {
        return;
    }
    listener->park_loaded(job, park);
}

void Main::compute_gui_layout(engine::gui::GuiLayout* layout, engine::gui::Rect* viewport) const {
    auto* renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        viewport->x = 0;
        viewport->y = 0;
        viewport->width = 0;
        viewport->height = 0;
        *layout = {};
        return;
    }
    auto const back_buffer = renderer->get_back_buffer_size();
    *layout = {};
    layout->scale_x = 1.0f;
    layout->scale_y = 1.0f;
    if (video_export != nullptr) {
        layout->size = video_export->size;
        back_buffer.fit_viewport(viewport, &layout->size, false);
        return;
    }
    engine::gui::Size size;
    if (auto const* display = engine::head_mounted_display(); display != nullptr) {
        if (!display->active || display->asynchronous == engine::AsynchronousMode::synchronous) {
            layout->size = {.width = 1000, .height = 900};
            layout->depth = 0.0014f;
            viewport->x = 0;
            viewport->y = 0;
            viewport->width = back_buffer.width;
            viewport->height = back_buffer.height;
            return;
        }
        if (engine::Renderer::instance() != nullptr) {
            size = {.width = display->gui_width, .height = display->gui_height};
        }
    } else if (engine::Renderer::instance() != nullptr) {
        size = window_render_size(1.0f);
    }
    layout->size = size;
    if (!stereo_mode()) {
        back_buffer.fit_viewport(viewport, &layout->size, false);
        return;
    }
    layout->size.width = size.width * 2;
    layout->scale_x = 0.5f;
    layout->scale_y = 1.0f;
    viewport->x = 0;
    viewport->y = 0;
    viewport->width = back_buffer.width;
    viewport->height = back_buffer.height;
}

bool status_window_visible() {
    auto const* window = status_window();
    if (window == nullptr || !window->shown) {
        return false;
    }
    return !window->fading_out;
}

void show_status_window() {
    auto* window = status_window();
    if (window == nullptr) {
        return;
    }
    if (window->shown && !window->fading_out) {
        window->bring_to_front();
        return;
    }
    window->show();
}

void hide_status_window() {
    auto* window = status_window();
    if (window == nullptr || !window->shown || window->fading_out) {
        return;
    }
    window->hide();
}

void Main::open_help() {
    HelpBrowser::open_page("index.html");
}

void Main::browse_parks() {
    if (engine::gui::GuiState::instance()->has_dialog_window()) {
        return;
    }
    start_play(nullptr, false);
}

void Main::reset_head_mounted_view() {
    if (timedemo_statistics != nullptr) {
        return;
    }
    auto* display = engine::head_mounted_display();
    if (display == nullptr) {
        return;
    }
    display->recenter();
    if (auto* views = play_views_instance(); views != nullptr) {
        views->reset_view_pitches();
    }
}

bool faulty_omp_library() {
    return false;
}

void Main::log_welcome() const {
    engine::FilePath path;
    std::string text;
    auto const* platform = platform_name;
    engine::log_at_level(engine::LogLevel::notice)("Welcome to %s (%s %s)\n", application_name, version_text, platform);
    get_version_text(text);
    engine::log_at_level(engine::LogLevel::system)("Identifier: %s\n", text.c_str());
    engine::log_at_level(engine::LogLevel::system)("Compiled on %s %s\n", __DATE__, __TIME__);
    engine::log_at_level(engine::LogLevel::system)("Using %s (__cplusplus: %ld)\n", compiler_text, __cplusplus);
    engine::System::get_system_information(text);
    borderless_instead_of_windowed() = true;
    engine::log_at_level(engine::LogLevel::system)("System-Info:\n%s", text.c_str());
    auto const packages = engine::System::processor_information(engine::ProcessorInformation::processor_package_count);
    auto const cores = engine::System::processor_information(engine::ProcessorInformation::physical_processor_count);
    auto const threads = engine::System::processor_information(engine::ProcessorInformation::logical_processor_count);
    auto const hybrid = engine::System::processor_information(engine::ProcessorInformation::has_performance_levels);
    engine::log_at_level(engine::LogLevel::system)("CPU Info: %d Packages, %d Cores, %d Threads\n", packages, cores, threads);
    log_processor_configuration(packages, cores, threads);
    if (hybrid != 0) {
        engine::leveled_log()(engine::LogLevel::system, "%s\n", "CPU has multiple performance levels (hybrid cores)");
    }
    engine::log_at_level(engine::LogLevel::system)("Cache line size: %d\n", engine::System::processor_information(engine::ProcessorInformation::cache_line_size));
    if (engine::System::get_user_name(text)) {
        engine::log_at_level(engine::LogLevel::system)("User Name: %s\n", text.c_str());
    }
    engine::System::get_current_directory(path);
    log_directory("Current directory: \"%s\"\n", path, text);
    log_directory("Exe path: \"%s\"\n", engine::executable_directory(), text);
    log_directory("Base directory: \"%s\"\n", engine::application_directory(), text);
    engine::System::get_special_directory(engine::SpecialDirectory::home, path, nullptr);
    log_directory("User Home Directory: \"%s\"\n", path, text);
    engine::System::get_special_directory(engine::SpecialDirectory::application_data, path, nullptr);
    log_directory("User Settings Directory: \"%s\"\n", path, text);
    engine::System::get_special_directory(engine::SpecialDirectory::cache, path, nullptr);
    log_directory("User Cache Directory: \"%s\"\n", path, text);
    engine::System::get_special_directory(engine::SpecialDirectory::documents, path, nullptr);
    log_directory("User Files Directory: \"%s\"\n", path, text);
    engine::System::get_special_directory(engine::SpecialDirectory::desktop, path, nullptr);
    log_directory("User Desktop Directory: \"%s\"\n", path, text);
    engine::System::get_temporary_directory(path);
    log_directory("Temp folder: \"%s\"\n", path, text);
    LibraryVersions versions;
    versions.collect();
    engine::log_at_level(engine::LogLevel::system)("zlib version: %s\n", versions.zlib_version_text.c_str());
    auto const flags = versions.zlib_compile_flags;
    engine::log_at_level(engine::LogLevel::system)("zlib compile flags: 0x%X", flags);
    log_zlib_compile_flags(flags);
    engine::log_at_level(engine::LogLevel::system)("LibVorbis version: %s\n", versions.vorbis_version.c_str());
    engine::log_at_level(engine::LogLevel::system)("LibTheora version: %s\n", versions.theora_version.c_str());
    if (faulty_omp_library()) {
        engine::leveled_log()(engine::LogLevel::warning, "%s\n", "WARNING: Linked against faulty omp library");
    }
    if (timedemo_statistics != nullptr) {
        engine::leveled_log()(engine::LogLevel::notice, "%s\n", "Time Demo activated!");
    }
    if (auto const attempt = static_cast<std::uint32_t>(renderer_type) - 1; attempt < RENDERER_ATTEMPTS.size()) {
        engine::leveled_log()(engine::LogLevel::notice, "%s\n", RENDERER_ATTEMPTS[attempt]);
    }
    engine::log_at_level(engine::LogLevel::system)("System High DPI Scale Factor: %f\n", static_cast<double>(engine::System::stored_backing_scale_factor()));
    auto& unknown_parameters = startup_parameters().unknown_parameters;
    for (auto const& parameter : unknown_parameters) {
        engine::log_at_level(engine::LogLevel::notice)("Unknown startup parameter: %s\n", parameter.c_str());
        if (parameter == "-telemetry") {
            engine::leveled_log()(engine::LogLevel::warning, "%s\n", "  Hint: For Telemetry Server, use --telemetry (with two minus signs).");
        }
    }
    unknown_parameters.clear();
    unknown_parameters.shrink_to_fit();
}

void Main::prepare_render_view(engine::RendererContext*, engine::ViewState* view, engine::MainView const* target) const {
    auto const* main_target = main_view.get();
    if (main_target == target && view_profiling_active()) {
        auto* statistics = TimeStatistics::instance();
        statistics->interval_start_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    }
    view->level_of_detail_position = view->camera_position;
    engine::Vector3<float> const view_direction = {
        .x = -view->camera.rows[0][2],
        .y = -view->camera.rows[1][2],
        .z = -view->camera.rows[2][2],
    };
    view->view_direction = view_direction;
    engine::Vector3<float> sun_direction = {};
    auto& aberration = engine::ChromaticAberration::instance();
    aberration.scale = 5.0f;
    auto& water = render_water_flags();
    water.terrain_water_visible = false;
    water.water_surface_visible = false;
    aberration.strength = settings()->chromatic_aberration_effect ? 0.0015f : 0.0f;
    auto sun_shadows = false;
    auto terrain_present = false;
    auto water_rendering = false;
    auto const state = application_state();
    auto* park = rendered_park;
    if ((state == ApplicationState::menu || state == ApplicationState::editor || state == ApplicationState::play) && park != nullptr) {
        if (!has_flag(view->flags, engine::ViewStateFlag::orthographic) && park->sun_light != nullptr) {
            auto const* light = park->sun_light.get();
            auto const height = light->direction.y;
            if (height > 0.0f && (light->color.x != 0.0f || light->color.y != 0.0f || light->color.z != 0.0f)) {
                sun_direction = {.x = light->direction.x, .y = height, .z = light->direction.z};
                sun_shadows = true;
            }
        }
        auto* terrain = park->terrain.get();
        terrain_present = terrain != nullptr;
        auto terrain_water = false;
        if (terrain != nullptr) {
            terrain_water = terrain->setup_render(*view);
            water.terrain_water_visible = terrain_water;
        } else {
            water.terrain_water_visible = false;
        }
        if (terrain_water) {
            water.water_surface_visible = false;
            water_rendering = true;
        } else if (park->water != nullptr) {
            water.water_surface_visible = true;
            water_rendering = true;
        }
    }
    engine::set_engine_option(engine::EngineOption::water_rendering, water_rendering);
    engine::set_engine_option(engine::EngineOption::water_reflection,water.terrain_water_visible);
    if (sun_shadows_enabled) {
        engine::set_sun_shadows(sun_shadows && sun_shadows_allowed,&sun_direction);
    }
    auto const orthogonal_side_view = has_flag(view->flags, engine::ViewStateFlag::orthographic) && view_direction.y == 0.0f;
    water.camera_under_water = terrain_present && (orthogonal_side_view || view->camera_position.y < 0.0f);
    if (main_target != target || !view_profiling_active()) {
        return;
    }
    auto* statistics = TimeStatistics::instance();
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    statistics->accumulate(9, now - statistics->interval_start_milliseconds);
    statistics->interval_start_milliseconds = now;
}

ApplicationState& application_state() {
    static ApplicationState state = ApplicationState::idle;
    return state;
}

bool& head_mounted_mode() {
    static bool mode = false;
    return mode;
}

bool& borderless_instead_of_windowed() {
    static bool enabled = false;
    return enabled;
}

bool frame_latency_control_available() {
    return engine::RendererStaticFlags::instance().frame_latency_control_available;
}

RenderWaterFlags& render_water_flags() {
    static RenderWaterFlags flags;
    return flags;
}

namespace {
constexpr std::uint16_t temporal_antialiasing_flags = 0x40;

constexpr std::uint16_t temporal_antialiasing_with_history_flags = 0xc0;

std::uint16_t antialiasing_view_flags(AntialiasingMode mode) {
    if (mode == AntialiasingMode::smaa_temporal_2x) {
        return temporal_antialiasing_flags;
    }
    if (mode == AntialiasingMode::taa_and_smaa) {
        return temporal_antialiasing_with_history_flags;
    }
    return 0;
}

bool same_size(engine::gui::Size const& first, engine::gui::Size const& second) {
    return first.width == second.width && first.height == second.height;
}

bool main_view_matches(engine::MainView const& view, std::uint16_t flags, engine::gui::Size const& size, std::uint8_t msaa) {
    return view.flags == flags && same_size(view.size, size) && same_size(view.render_size, size) && view.msaa == msaa;
}

void recreate_coverage_buffer(SoftwareOcclusionBufferState& buffer, engine::JobState& job, engine::gui::Size const& size) {
    buffer.coverage_buffer.reset();
    if (buffer.occlusion == nullptr) {
        return;
    }
    buffer.coverage_buffer = engine::CoverageBufferHelper::create(job, &size, &size);
    if (buffer.coverage_buffer == nullptr) {
        engine::throw_runtime_exception("Cannot create coverage buffer");
    }
}

void recreate_hdr_helper(Main& main, engine::JobState& job) {
    main.hdr_helper.reset();
    main.hdr_helper = std::make_unique<engine::HDRHelper>();
    if (!main.hdr_helper->create(job)) {
        engine::throw_runtime_exception("Cannot create HDRHelper");
    }
}
}

engine::gui::Size Main::window_render_size(float scale) {
    auto width = engine::back_buffer_size().width;
    auto height = engine::back_buffer_size().height;
    if (stereo_mode() && application_state() != ApplicationState::editor) {
        width = std::max(width / 2, 1);
        height = std::max(height, 1);
    }
    return {.width = std::max(static_cast<std::int32_t>(std::lround(static_cast<float>(width) * scale)), 1),
            .height = std::max(static_cast<std::int32_t>(std::lround(static_cast<float>(height) * scale)), 1)};
}

float Main::scene_render_scale() const {
    if (video_export != nullptr || engine::head_mounted_display() != nullptr || stereo_mode() || application_state() == ApplicationState::editor ||
        engine::window_fullscreen_mode() == engine::FullscreenMode::exclusive) {
        return 1.0f;
    }
    return static_cast<float>(mutable_settings()->render_scale) / 100.0f;
}

bool Main::gui_drawn_after_present() const {
    return scene_render_scale() < 1.0f;
}

engine::gui::Size Main::render_target_size() const {
    if (engine::Renderer::instance() == nullptr) {
        return {};
    }
    if (video_export != nullptr) {
        return video_export->size;
    }
    if (auto const* display = engine::head_mounted_display(); display != nullptr) {
        return {.width = display->gui_width, .height = display->gui_height};
    }
    return window_render_size(scene_render_scale());
}

void Main::resize_render_targets() {
    if (!renderer_objects_created) {
        return;
    }
    engine::JobState job;
    std::uint8_t msaa = 0;
    std::uint16_t view_flags = 0;
    if (renderer_supports_antialiasing(engine::Renderer::instance(), mutable_settings()->fsaa, &msaa)) {
        view_flags = antialiasing_view_flags(mutable_settings()->fsaa);
    } else {
        mutable_settings()->fsaa = AntialiasingMode::smaa_1x;
        msaa = 0;
    }
    auto const size = render_target_size();
    auto const* const existing = main_view.get();
    if (!render_targets_recreate_requested && existing != nullptr && main_view_matches(*existing, view_flags, size, msaa)) {
        return;
    }
    render_targets_recreate_requested = false;
    main_view.reset();
    auto const created_flags = view_flags;
    main_view = engine::create_g_buffer(job, size, size, msaa, &created_flags);
    if (main_view == nullptr) {
        engine::throw_runtime_exception("Cannot create GBuffer");
    }
    for (auto& buffer : occlusion_buffers) {
        recreate_coverage_buffer(buffer, job, size);
    }
    recreate_hdr_helper(*this, job);
}

namespace {
constexpr std::uint32_t WATER_CLIP_PLANE_INDEX = 6;

constexpr std::uint8_t OCCLUSION_VIEW_SUBMITTED = 1;

constexpr std::uint8_t OCCLUSION_VIEW_WAITING = 2;
}

void Main::start_occlusion_views(engine::RendererContext* context, engine::ViewState* view_state, engine::MainView const* target, bool primary) {
    auto* const current_main_view = main_view.get();
    auto const secondary_target = current_main_view != target;
    if (current_main_view == target && view_profiling_active()) {
        TimeStatistics::instance()->interval_start_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    }
    auto& buffer = occlusion_buffers[primary ? 0 : 1];
    buffer.views_pending = {};
    ASSERT(!view_state->has_plane(WATER_CLIP_PLANE_INDEX));
    if (software_occlusion_culling_mode() != OcclusionCullingMode::off) {
        engine::ViewState final_view(*view_state);
        auto const playing_main_view = current_main_view == target && application_state() == nolimits::ApplicationState::play;
        engine::Sizei coverage_size = {};
        engine::Sizei target_size = {};
        auto near_depth = 0.0f;
        engine::Matrix4x3rm<float> coverage_transformation;
        engine::Matrix4x3rm<float> near_transformation;
        float const* coverage = nullptr;
        if (playing_main_view) {
            final_view.extra_data_slot_index = buffer.final_entity_extra_data_slot.index;
            ASSERT(buffer.coverage_buffer != nullptr);
            coverage = buffer.coverage_buffer->read_coverage(context, &coverage_transformation);
            if (coverage != nullptr) {
                auto const* const sizes = buffer.coverage_buffer.get();
                coverage_size = {.width = sizes->reduced_size.width, .height = sizes->reduced_size.height};
                target_size = {.width = sizes->grid_size.width, .height = sizes->grid_size.height};
                near_transformation = coverage_transformation;
                if (auto* const views = nolimits::play_views_instance(); views != nullptr) {
                    near_transformation = view_state->camera;
                    near_depth = views->own_view_controller.ride_view ? 6.0f : 1.5f;
                }
            }
        }
        buffer.views_pending = {OCCLUSION_VIEW_WAITING, OCCLUSION_VIEW_WAITING, OCCLUSION_VIEW_WAITING};
        auto* const park = rendered_park;
        auto const without_water = render_water_flags().camera_under_water || park == nullptr;
        if (!without_water && engine::RenderOptions::instance().water_reflection && !park->view_above_water(&final_view)) {
            engine::Plane<float> const water_surface = {.normal = {.x = 0, .y = 1, .z = 0}, .offset = 0.23f};
            final_view.set_plane(WATER_CLIP_PLANE_INDEX, water_surface);
        }
        engine::ViewState reflection_view(*view_state);
        auto const final_render_layers = final_view.render_layer_mask;
        engine::ViewState refraction_view(*view_state);
        reflection_view.pass_key.flags |= engine::ViewPassFlag::reflection;
        refraction_view.pass_key.flags |= engine::ViewPassFlag::refraction;
        if (playing_main_view) {
            reflection_view.extra_data_slot_index = buffer.reflection_entity_extra_data_slot.index;
            refraction_view.extra_data_slot_index = buffer.refraction_entity_extra_data_slot.index;
        }
        auto reflection_requested = false;
        auto refraction_requested = false;
        if (render_water_flags().terrain_water_visible && !without_water && engine::RenderOptions::instance().water_rendering) {
            if (auto* const helper = engine::current_water_render_helper(); helper != nullptr) {
                reflection_view.level_of_detail_distance_bias = view_state->level_of_detail_distance_bias;
                reflection_view.level_of_detail_distance_scale = view_state->level_of_detail_distance_scale * engine::ChromaticAberration::instance().scale;
                helper->set_reflection_view(&reflection_view);
                auto const plane = water_clip_plane(park->terrain.get());
                reflection_view.set_plane(WATER_CLIP_PLANE_INDEX, {.normal = {.x = plane.x, .y = plane.y, .z = plane.z}, .offset = plane.w});
                reflection_requested = true;
                buffer.views_pending[1] = OCCLUSION_VIEW_SUBMITTED;
            }
        }
        if (render_water_flags().terrain_water_visible && park != nullptr && engine::RenderOptions::instance().water_reflection) {
            if (engine::current_water_render_helper() != nullptr) {
                auto outside_environment = false;
                if (render_water_flags().camera_under_water && !has_flag(view_state->flags, engine::ViewStateFlag::orthographic)) {
                    std::int32_t environment = 0;
                    auto strength = 0.0f;
                    outside_environment = !park->find_sound_environment(0, view_state->camera_position, environment, strength);
                }
                auto const plane = water_reflection_clip_plane(park->terrain.get(), outside_environment);
                refraction_view.set_plane(WATER_CLIP_PLANE_INDEX, {.normal = {.x = plane.x, .y = plane.y, .z = plane.z}, .offset = plane.w});
                refraction_requested = true;
                buffer.views_pending[2] = OCCLUSION_VIEW_SUBMITTED;
            }
        }
        buffer.occlusion->submit(&final_view, final_render_layers, coverage, &coverage_size, &target_size, &coverage_transformation, &near_transformation,
                                 near_depth, refraction_requested, &refraction_view, reflection_requested, &reflection_view,
                                 software_occlusion_culling_mode() != OcclusionCullingMode::without_occluders);
        buffer.views_pending[0] = OCCLUSION_VIEW_SUBMITTED;
    }
    if (secondary_target || !view_profiling_active()) {
        return;
    }
    auto* const statistics = TimeStatistics::instance();
    auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
    statistics->accumulate(9, now - statistics->interval_start_milliseconds);
    statistics->interval_start_milliseconds = now;
}

namespace {
char const* const opengl_device_unsupported =
    "VR device cannot be used. The currently active renderer (OpenGL) does not support the VR device. Only OpenVR devices are supported by this "
    "renderer.";
}

void Main::initialize_occlusion_buffers() {
    initialize_park_session_globals();
    auto const secondary = stereo_mode() || engine::head_mounted_display() != nullptr;
    auto const scale = occlusion_buffer_scale();
    auto const create = [scale](SoftwareOcclusionBufferState& buffer) {
        buffer.occlusion = std::make_unique<engine::SoftwareOcclusionState>();
        buffer.occlusion->buffer_scale = scale;
        buffer.allocate_extra_data_slots();
    };
    create(occlusion_buffers[0]);
    if (secondary) {
        create(occlusion_buffers[1]);
    }
    engine::gui::GuiLayout layout;
    engine::gui::Rect viewport;
    compute_gui_layout(&layout, &viewport);
    initialize_user_interface(&viewport, &layout);
    if (update_timer != nullptr) {
        return;
    }
    update_timer.reset(new engine::gui::MethodFunctionGuiTimerCallback<Main>(this, &Main::on_timer));
    engine::gui::register_timer(update_timer.get());
}

void Main::detect_virtual_reality(std::uint16_t* options, engine::Renderer* renderer) {
    head_mounted_mode() = false;
    head_mounted_view_mirrored = false;
    sound_device_overridden = false;
    if (virtual_reality_mode == VirtualRealityMode::disabled || stereo_mode()) {
        return;
    }
    auto const detection_options = static_cast<DeviceSelectionOption>(*options);
    auto const device = detect_virtual_reality_device(&detection_options);
    if (device == DetectedDeviceKind::none) {
        if (!head_mounted_mode()) {
            deinitialize_virtual_reality_device();
        }
        return;
    }
    auto renderer_supports_device = false;
    auto renderer_supports_open_vr = false;
    if (renderer != nullptr) {
        renderer_supports_device = renderer->get_boolean(engine::RendererBoolean::direct3d_11);
        renderer_supports_open_vr = renderer->get_boolean(engine::RendererBoolean::opengl);
    }
    auto usable = false;
    if (renderer_supports_device && device != DetectedDeviceKind::other) {
        usable = true;
    } else {
        usable = renderer_supports_open_vr && device == DetectedDeviceKind::open_vr;
    }
    if (virtual_reality_mode == VirtualRealityMode::automatic &&
        engine::System::show_message_box(engine::System::MessageBoxStyle::yes_no | engine::System::MessageBoxStyle::informational, application_name,
                                       "VR device detected. Do you want to start in VR mode?") != engine::System::MessageBoxResult::yes) {
        if (!head_mounted_mode()) {
            deinitialize_virtual_reality_device();
        }
        return;
    }
    if (!usable) {
        if (!renderer_supports_device) {
            engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::informational, application_name,
                                           opengl_device_unsupported);
        }
        if (!head_mounted_mode()) {
            deinitialize_virtual_reality_device();
        }
        return;
    }
    {
        std::string error;
        auto creation_options = static_cast<DeviceSelectionOption>(*options);
        if (timedemo_statistics != nullptr) {
            creation_options |= DeviceSelectionOption::timedemo;
            *options = static_cast<std::uint16_t>(creation_options);
        }
        create_virtual_reality_device(&creation_options, &error);
        if (auto* display = engine::head_mounted_display(); display != nullptr) {
            display->gui_width = display->render_target_size.width;
            display->gui_height = display->render_target_size.height;
            auto const mirrored = display->device_type();
            display->device_type();
            head_mounted_mode() = true;
            head_mounted_view_mirrored = mirrored == engine::VirtualRealityDeviceType::oculus;
            engine::log_at_level(engine::LogLevel::notice)("Using VR Device: %s\n", display->name());
        } else {
            std::string message = "VR Device cannot be initialized";
            if (!error.empty()) {
                message.append("\nError: ");
                message.append(error.data(), error.size());
                engine::log_at_level(engine::LogLevel::detail)("%s\n", message.c_str());
            }
            engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::critical, application_name, message.c_str());
        }
    }
    if (head_mounted_mode()) {
        return;
    }
    deinitialize_virtual_reality_device();
}

namespace {
constexpr std::uint8_t loading_gui_mouse_mode = 4;

constexpr std::uint8_t playing_gui_mouse_mode = 3;

constexpr std::int32_t ALL_JOB_MESSAGES = 10;
}

void Main::apply_current_gui_layout() {
    engine::gui::GuiLayout layout;
    engine::gui::Rect viewport;
    compute_gui_layout(&layout, &viewport);
    engine::gui::gui_parameters().apply_layout(&layout, &viewport);
}

void Main::activate_head_mounted_display() {
    auto* display = engine::head_mounted_display();
    if (display == nullptr || display->active) {
        return;
    }
    display->set_active(true);
    if (!display->active) {
        gui_layout_pending = false;
        return;
    }
    auto const asynchronous = display->asynchronous;
    gui_layout_pending = asynchronous != engine::AsynchronousMode::synchronous;
    if (asynchronous == engine::AsynchronousMode::synchronous) {
        return;
    }
    apply_current_gui_layout();
}

bool Main::apply_head_mounted_display_state(bool active) {
    auto* display = engine::head_mounted_display();
    if (display == nullptr) {
        return false;
    }
    auto const was_active = display->active;
    if (!active) {
        if (!was_active) {
            return false;
        }
        display->set_active(false);
        if (gui_layout_pending) {
            gui_layout_pending = false;
            apply_current_gui_layout();
        }
        return false;
    }
    if (was_active) {
        return true;
    }
    display->set_active(true);
    if (!display->active) {
        gui_layout_pending = false;
        return true;
    }
    auto const asynchronous = display->asynchronous;
    gui_layout_pending = asynchronous != engine::AsynchronousMode::synchronous;
    if (asynchronous != engine::AsynchronousMode::synchronous) {
        apply_current_gui_layout();
    }
    return true;
}

void Main::deactivate_head_mounted_display() {
    auto* display = engine::head_mounted_display();
    if (display == nullptr || !display->active) {
        return;
    }
    display->set_active(false);
    if (!gui_layout_pending) {
        return;
    }
    gui_layout_pending = false;
    apply_current_gui_layout();
}

void Main::refresh_reflections() {
    play_redraw_requested = true;
}

void Main::start_play(engine::FilePath const* path, bool paused) {
    auto const previous_mouse_mode = gui_mouse_mode();
    engine::FilePath park_path;
    engine::JobState job;
    if (timedemo_statistics != nullptr) {
        auto const* current = settings();
        char const* warning = nullptr;
        if (current->vertical_sync) {
            warning = "Vertical sync activated which might result in limited fps in timedemo";
        } else if (current->limit_frame_rate) {
            warning = "Frame rate limitation activated which might result in limited fps in timedemo";
        }
        if (warning != nullptr) {
            auto const buttons = engine::gui::MessageDialogFlag::ok_cancel | engine::gui::MessageDialogFlag::warning_icon;
            if (engine::gui::MessageDialog::show_modal("Warning", warning, &buttons) == engine::gui::DialogResult::cancelled) {
                return;
            }
        }
    }
    auto step = job.begin_progress_step(4);
    step.set(3, nullptr);
    auto opened = false;
    if (path != nullptr) {
        if (Park::instance() != nullptr && close_park_with_query(false)) {
            show_main_menu();
        }
        if (Park::instance() == nullptr) {
            park_path.assign(*path);
        }
    } else if (Park::instance() == nullptr) {
        std::vector<engine::FilePath> selected;
        std::uint8_t const browse_mode = 0;
        auto* browser = obtain_park_browser(&browse_mode);
        if (browser->run(&selected, false) == engine::gui::DialogResult::accepted && !selected.empty()) {
            park_path.assign(selected.front());
        }
    } else {
        release_info_window();
        release_main_window();
        release_loading_view();
        opened = true;
    }
    auto const has_path = !park_path.text.empty();
    auto show_cursor = false;
    if (has_path) {
        activate_head_mounted_display();
        release_info_window();
        release_main_window();
        release_loading_view();
        hide_menu_background();
        application_state() = ApplicationState::loading;
        redraw_requested = true;
        engine::Renderer::instance()->hide_cursor();
        if (head_mounted_mode()) {
            set_gui_mouse_mode(loading_gui_mouse_mode);
        }
        bool fills_screen = false;
        prepare_loading_screen(&job, &park_path, &fills_screen);
        engine::set_job_status(job, "Loading...", fills_screen ? engine::JobStatusStyle::compact_lowered : engine::JobStatusStyle::compact);
        engine::pump_job_progress(&job, true);
        if (load_park(job, park_path)) {
            opened = true;
        }
        auto const messages = job_reported_messages(job);
        if (messages) {
            if (path != nullptr) {
                deactivate_head_mounted_display();
            }
            if (head_mounted_mode()) {
                set_gui_mouse_mode(playing_gui_mouse_mode);
            }
            engine::Renderer::instance()->show_cursor();
            auto level = ALL_JOB_MESSAGES;
            if (park_package != nullptr) {
                level = settings()->errors_and_warnings == MessageWindowPolicy::no_package_warnings ||
                                settings()->errors_and_warnings == MessageWindowPolicy::no_package_messages
                            ? 0
                            : ALL_JOB_MESSAGES;
            }
            engine::show_job_messages(&job, level);
        }
        show_cursor = !messages;
        if (!opened && path != nullptr) {
            deactivate_head_mounted_display();
        }
    }
    if (opened) {
        if (job.progress_visible()) {
            step.set(1, nullptr);
            enter_play(job, paused);
        } else {
            engine::JobState play_job;
            show_starting_up(play_job);
            enter_play(play_job, paused);
        }
    } else {
        if (head_mounted_mode()) {
            set_gui_mouse_mode(static_cast<std::uint8_t>(previous_mouse_mode));
        }
        job.close_progress();
        if (has_path) {
            show_main_menu();
        }
    }
    if (show_cursor) {
        engine::Renderer::instance()->show_cursor();
    }
}

void Main::handle_shortcut_key(std::int32_t key, bool pressed) {
    auto const& commands = settings()->command_list.commands;
    auto const count = static_cast<std::int32_t>(commands.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const& command = commands[static_cast<std::size_t>(index)];
        auto const first_matches = command.key != 0 && command.key == key;
        auto const second_matches = command.second_key != 0 && command.second_key == key;
        if (!first_matches && !second_matches) {
            continue;
        }
        switch (command.identifier) {
        case static_cast<std::uint8_t>(PlayCommand::recenter_vr): {
            auto* display = engine::head_mounted_display();
            if (display == nullptr) {
                return;
            }
            if (timedemo_statistics == nullptr) {
                display->recenter();
                if (auto* views = play_views_instance(); views != nullptr) {
                    views->reset_view_pitches();
                }
            }
            engine::gui::suppress_next_character();
            return;
        }
        case static_cast<std::uint8_t>(PlayCommand::show_messages):
            if (!pressed) {
                return;
            }
            if (status_window_visible()) {
                hide_status_window();
            } else {
                show_status_window();
            }
            engine::gui::suppress_next_character();
            return;
        default:
            if (command.identifier != static_cast<std::uint8_t>(PlayCommand::open_help) || !pressed) {
                return;
            }
            HelpBrowser::open_page("index.html");
            engine::gui::suppress_next_character();
            return;
        }
    }
}

bool Main::on_message(engine::RendererMessage message, void* data) {
    switch (message) {
    case engine::RendererMessage::close_request:
        engine::leveled_log()(engine::LogLevel::detail, "%s", "Close Window Message received\n");
        if (application_state() == ApplicationState::editor && editor_instance != nullptr) {
            return editor_instance->query_close();
        }
        return true;
    case engine::RendererMessage::open_file: {
        if (data == nullptr || (editor_instance == nullptr && Main::instance() == nullptr)) {
            return true;
        }
        auto const* path = static_cast<engine::FilePath const*>(data);
        std::string extension;
        path->get_extension(extension);
        engine::to_lower(extension);
        if (extension == ".nl2sco" && editor_instance != nullptr) {
            editor_instance->open_scenery_object(path);
        } else {
            open_park(*path, false);
        }
        return true;
    }
    case engine::RendererMessage::can_cut:
        return engine::gui::is_initialized() && engine::gui::focus_view_can_cut();
    case engine::RendererMessage::cut:
        if (!engine::gui::is_initialized()) {
            return false;
        }
        gui_cut();
        return true;
    case engine::RendererMessage::can_copy:
        return engine::gui::is_initialized() && engine::gui::focus_view_can_copy();
    case engine::RendererMessage::copy:
        if (!engine::gui::is_initialized()) {
            return false;
        }
        gui_copy();
        return true;
    case engine::RendererMessage::can_paste:
        return engine::gui::is_initialized() && engine::gui::focus_view_can_paste();
    case engine::RendererMessage::paste:
        if (!engine::gui::is_initialized()) {
            return false;
        }
        gui_paste();
        return true;
    case engine::RendererMessage::can_select_all:
        return engine::gui::is_initialized() && engine::gui::focus_view_can_select_all();
    case engine::RendererMessage::select_all:
        if (!engine::gui::is_initialized()) {
            return false;
        }
        gui_select_all();
        return true;
    case engine::RendererMessage::activation: {
        if (!engine::gui::is_initialized()) {
            return false;
        }
        auto const active = *static_cast<engine::ApplicationActivation const*>(data);
        if (active != engine::ApplicationActivation::deactivated || !head_mounted_mode()) {
            set_gui_application_active(active);
        }
        if (auto* play = Play::instance(); play != nullptr) {
            play->set_application_active(active);
        }
        return false;
    }
    case engine::RendererMessage::cancel_active_window:
        if (!engine::gui::is_initialized()) {
            return false;
        }
        gui_cancel_active_window();
        return true;
    case engine::RendererMessage::commit_editor_changes:
        if (editor_instance == nullptr) {
            return false;
        }
        editor_instance->commit_pending_changes();
        editor_instance->refresh_panels();
        return false;
    case engine::RendererMessage::redraw_request:
        if (editor_instance != nullptr) {
            editor_instance->commit_pending_changes();
            editor_instance->refresh_panels();
        }
        engine::Renderer::trigger_pending_frame();
        return true;
    case engine::RendererMessage::custom_window_message:
        if (data == nullptr) {
            return true;
        }
        if (as_default_audio_device_changed_message(data) != nullptr) {
            if (auto* layer = engine::SoundLayer::instance(); layer != nullptr) {
                layer->reopen_device(nullptr, nullptr, 0);
            }
            return true;
        }
        if (auto* telemetry = dynamic_cast<TelemetryWindowMessage*>(static_cast<engine::CustomWindowMessage*>(data)); telemetry != nullptr) {
            handle_telemetry_message(telemetry);
        }
        return true;
    case engine::RendererMessage::base_directory_query: {
        auto* query = static_cast<BaseDirectoryQuery*>(data);
        std::int32_t expected_kind = 0;
        if (!default_browser_directory().text.empty()) {
            if (query->kind == 0) {
                query->directory.assign(default_browser_directory());
                query->name.assign("Home");
                return true;
            }
            expected_kind = 1;
        }
        auto* park = Park::instance();
        if (park == nullptr) {
            return false;
        }
        auto const& park_path = park->file_path();
        if (park_path.text.empty()) {
            return false;
        }
        if (park_path.text.front() != '/' && park_path.protocol_separator() != -1) {
            return false;
        }
        if (query->kind != expected_kind) {
            return false;
        }
        query->directory.assign(Park::instance()->file_path());
        query->name.assign("Park Base");
        return true;
    }
    case engine::RendererMessage::text_input_plain:
    case engine::RendererMessage::text_input_multiline:
    case engine::RendererMessage::text_input_numeric:
        return true;
    case engine::RendererMessage::display_changed:
        apply_interface_scale();
        engine::Renderer::trigger_pending_frame();
        return true;
    case engine::RendererMessage::system_theme_changed:
        if (set_gui_theme(settings()->gui_theme) && menu_background != nullptr) {
            show_menu_background();
        }
        engine::Renderer::trigger_pending_frame();
        return true;
    default:
        return false;
    }
}

bool Main::close_park_with_query(bool forced) {
    auto* park = Park::instance();
    if (park == nullptr) {
        return Park::instance() == nullptr;
    }
    if (!forced && engine::Renderer::instance()->get_boolean(engine::RendererBoolean::document_edited) && !park->read_only) {
        auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::warning_icon;
        auto const answer = engine::gui::MessageDialog::show_modal(
            "Closing Park",
            "The park was modified inside the editor and contains changes that are not saved yet.\nAre you sure to close the park without saving?",
            &buttons);
        if (answer != engine::gui::DialogResult::answered_yes) {
            return Park::instance() == nullptr;
        }
    }
    engine::JobState job;
    if (!forced) {
    }
    play_from_editor = false;
    unload_park(job);
    return Park::instance() == nullptr;
}

bool Main::close_park_from_menu() {
    if (Park::instance() != nullptr && close_park_with_query(false)) {
        show_main_menu();
    }
    return Park::instance() == nullptr;
}

void Main::show_info_window() {
    if (info_window == nullptr) {
        info_window.reset(new InfoDialog());
    }
    info_window->show();
}

void Main::hide_main_menu() {
    head_mounted_main_menu.reset();
    hide_menu_background();
    application_state() = ApplicationState::idle;
    release_info_window();
    release_main_window();
    release_loading_view();
}

void Main::close_window(bool store_settings, bool keep_window_placement) {
    if (store_settings) {
        if (!keep_window_placement && !head_mounted_mode()) {
            auto* current = mutable_settings();
            engine::gui::Rect rectangle;
            auto state = engine::WindowState::normal;
            engine::Renderer::instance()->get_window_rectangle(&rectangle, &state);
            current->window_x = rectangle.x;
            current->window_y = rectangle.y;
            current->window_width = rectangle.width;
            current->window_height = rectangle.height;
            current->window_state = state;
        }
        mutable_settings()->console_opened = status_window_visible();
    }
    switch (application_state()) {
    case ApplicationState::menu:
    case ApplicationState::dialog:
        hide_main_menu();
        break;
    case ApplicationState::editor:
        leave_edit();
        break;
    case ApplicationState::play:
        leave_play();
        break;
    default:
        break;
    }
    if (editor_instance != nullptr) {
        leave_edit();
    }
    engine::leveled_log()(engine::LogLevel::notice, "%s\n", "Closing window...");
    {
        engine::JobState job;
        engine::finish_background_jobs(job, true);
        engine::prune_expired_weak_references(true);
    }
    engine::wait_for_background_jobs(5000);
    engine::Renderer::instance()->destroy_window(0);
}

namespace {
constexpr double MICROSECONDS_PER_SECOND = 1000000.0;

constexpr std::uint8_t cleared_message_option_flag = 0;
}

double Main::frames_per_second(std::uint32_t frame_microseconds) {
    if (frame_microseconds == 0) {
        return MICROSECONDS_PER_SECOND;
    }
    return MICROSECONDS_PER_SECOND / static_cast<double>(frame_microseconds);
}

namespace {
constexpr auto loading_view_style = engine::gui::WindowStyle::without_focus_state | engine::gui::WindowStyle::without_fading | engine::gui::WindowStyle::base_window;

constexpr auto head_mounted_loading_view_style = loading_view_style | engine::gui::WindowStyle::hidden_from_pointer;

constexpr auto menu_background_style = engine::gui::WindowStyle::custom_background | engine::gui::WindowStyle::without_shadow |
                                       engine::gui::WindowStyle::without_default_focus | engine::gui::WindowStyle::without_fading |
                                       engine::gui::WindowStyle::base_window;

constexpr auto head_mounted_menu_background_style = menu_background_style | engine::gui::WindowStyle::hidden_from_pointer;

constexpr std::uint32_t PROFILING_REPORT_INTERVAL_MILLISECONDS = 500;

bool clears_to_black_with_head_mounted_display(ApplicationState state) {
    return state == ApplicationState::menu || state == ApplicationState::loading || state == ApplicationState::entering_play ||
           state == ApplicationState::video_intro;
}

bool routes_click_to_gui(ApplicationState state) {
    return state == ApplicationState::menu || state == ApplicationState::loading || state == ApplicationState::entering_play ||
           state == ApplicationState::dialog;
}

bool skips_cube_map_in_state(ApplicationState state) {
    return state == ApplicationState::idle || state == ApplicationState::loading || state == ApplicationState::entering_play;
}

std::uint32_t reflection_cube_map_update_interval(Park const* park) {
    constexpr std::uint32_t MAXIMUM_INTERVAL = 0x2710;
    if (park->day_sim == nullptr) {
        return MAXIMUM_INTERVAL;
    }
    auto const* const settings = mutable_settings();
    std::uint32_t interval = 0x2a300u;
    if (!settings->day_cycle_use_current_time) {
        auto const scaled = settings->day_cycle_length * 120.0f;
        auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
        interval = static_cast<std::uint32_t>(static_cast<std::int32_t>(scaled + rounding));
    }
    return interval < MAXIMUM_INTERVAL ? interval : MAXIMUM_INTERVAL;
}

engine::FilePath const& loading_image_path(Park const& park) {
    return park.park_file_value;
}
}

void Main::layout_main_windows() {
    if (main_window == nullptr && loading_view == nullptr && menu_background == nullptr) {
        return;
    }
    engine::gui::GuiLayout layout;
    engine::gui::Rect viewport;
    compute_gui_layout(&layout, &viewport);
    auto const width = layout.size.width;
    auto const height = layout.size.height;
    if (auto* main_window = this->main_window.get(); main_window != nullptr) {
        auto* window = main_window;
        auto const window_width = window->rect.width;
        auto const window_height = window->rect.height;
        window->set_frame((width - window_width) / 2, static_cast<std::int32_t>(static_cast<float>(height) * 0.9f - static_cast<float>(window_height)),
                           window_width, window_height);
    }
    if (auto* view = loading_view.get(); view != nullptr) {
        view->set_frame(0, 0, width, height);
    }
    if (menu_background != nullptr) {
        menu_background->place(layout.size);
    }
}

void Main::apply_temporal_sample_offset(engine::RenderFrameParameters* parameters) {
    auto const antialiasing = settings()->fsaa;
    TemporalSample const* sample = nullptr;
    if (antialiasing == AntialiasingMode::taa_and_smaa) {
        ++temporal_sample_counter;
        auto const index = static_cast<std::uint8_t>(temporal_sample_counter % 5);
        parameters->sample_index = index;
        sample = &five_temporal_samples()[index];
    } else if (antialiasing == AntialiasingMode::smaa_temporal_2x) {
        ++temporal_sample_counter;
        auto const index = static_cast<std::uint8_t>(temporal_sample_counter & 1);
        parameters->sample_index = index;
        sample = &two_temporal_samples()[index];
    } else {
        parameters->sample_offset = {};
        parameters->sample_index = 0xff;
        parameters->sample_identifier = 0;
        return;
    }
    parameters->sample_identifier = sample->identifier;
    auto const x = sample->offset.x;
    auto y = sample->offset.y;
    parameters->sample_offset = {.x = x, .y = y};
    if (!engine::screen_texture_flipped()) {
        y = -y;
        parameters->sample_offset.y = y;
    }
    auto const scaled_x = x / static_cast<float>(render_frame_parameters.viewport.width);
    parameters->sample_offset.x = scaled_x + scaled_x;
    auto const scaled_y = y / static_cast<float>(render_frame_parameters.viewport.height);
    parameters->sample_offset.y = scaled_y + scaled_y;
}

void Main::update_reflection_cube_map(engine::RendererContext* context, Park* park, engine::ReflectionCubeMapHelper* helper) {
    auto const time = engine::engine_time().last_clock_milliseconds;
    switch (application_state()) {
    case ApplicationState::menu:
        helper->immediate_capture = true;
        if (redraw_requested) {
            helper->capture_position = park_camera_ceiling(park);
        }
        break;
    case ApplicationState::editor:
        helper->immediate_capture = true;
        helper->capture_position = park_camera_ceiling(park);
        break;
    case ApplicationState::play:
        if (!redraw_requested && !play_redraw_requested) {
            helper->request_update(time, reflection_cube_map_update_interval(park));
        } else {
            helper->up_to_date = false;
            helper->capture_position = park_camera_ceiling(park);
            helper->immediate_capture = true;
        }
        break;
    default:
        break;
    }
    engine::ReflectionCubeMapRender const render = [this, park](engine::RendererContext& render_context, engine::ReflectionCubeMapHelper& render_helper, std::int32_t face) {
        return enter_reflection_cube_map_render(park, render_context, render_helper, face);
    };
    helper->update(context, time, render);
}

bool Main::enter_reflection_cube_map_render(Park* park, engine::RendererContext& context, engine::ReflectionCubeMapHelper& helper, std::int32_t const& face) {
    auto const face_index = face;
    if (park == nullptr || park->sky_cube_map == nullptr) {
        render_reflection_cube_face(&context, face_index, &helper);
        return true;
    }
    auto* const cube_map = park->sky_cube_map.get();
    auto size = cube_map->size;
    auto const resolution = helper.resolution;
    if (size < resolution) {
        return false;
    }
    std::uint32_t mipmap = 0;
    while (size > resolution) {
        ++mipmap;
        size >>= 1;
    }
    if (mipmap >= cube_map->num_mipmaps || size != resolution) {
        return false;
    }
    auto const* const pixels = cube_map->face(face_index, static_cast<std::int32_t>(mipmap));
    helper.store_face(pixels, static_cast<std::uint32_t>(face_index), resolution);
    return false;
}

void Main::render_reflection_cube_face(engine::RendererContext* context, std::int32_t face, engine::ReflectionCubeMapHelper* helper) {
    constexpr std::uint32_t CAPTURE_LAYER_MASK = 0x8801;
    constexpr std::uint32_t capture_render_flags = 0x2001;
    auto const resolution = helper->resolution;
    if (resolution < 1) {
        return;
    }
    engine::RenderFrameParameters parameters;
    parameters.frame_flags |= engine::RenderFrameFlag::without_gui | engine::RenderFrameFlag::cube_map_position;
    parameters.cube_map_position = helper->capture_position;
    engine::gui::Rect const rectangle = {.x = 0, .y = 0, .width = resolution, .height = resolution};
    auto const shadows_allowed = sun_shadows_allowed;
    auto const shadows_active = sun_shadows_active;
    sun_shadows_allowed = false;
    sun_shadows_active = false;
    engine::ViewState view_state;
    view_state.pass_key = {.flags = engine::ViewPassFlag::cube_capture};
    parameters.cube_face = engine::FIRST_CUBE_FACES[static_cast<std::size_t>(face)];
    apply_render_frame_parameters(parameters, rectangle, view_state);
    view_state.render_layer_mask = CAPTURE_LAYER_MASK;
    view_state.render_flags = capture_render_flags;
    auto const depth_only = engine::cube_capture_renders_color() ? engine::ViewStateFlag{} : engine::ViewStateFlag::depth_only;
    view_state.flags = (view_state.flags & ~(engine::ViewStateFlag::depth_only | engine::ViewStateFlag::own_clear_color)) | depth_only |
                       engine::ViewStateFlag::without_present;
    reflection_capture_active = true;
    auto const saved_exposure = engine::exposure_value();
    engine::exposure_value() = 1.0f;
    auto const saved_desaturation = engine::desaturation;
    engine::desaturation = 0.0f;
    auto const saved_brightness = engine::brightness();
    engine::brightness() = 1.0f;
    auto const saved_sharpness = engine::sharpness;
    auto const saved_contrast = engine::contrast;
    engine::sharpness = 0.0f;
    engine::contrast = 0.0f;
    auto const saved_color_balance = engine::color_balance();
    engine::color_balance() = {.x = 1.0f, .y = 1.0f, .z = 1.0f};
    helper->render_view(context, &view_state);
    engine::exposure_value() = saved_exposure;
    engine::desaturation = saved_desaturation;
    engine::brightness() = saved_brightness;
    engine::sharpness = saved_sharpness;
    engine::contrast = saved_contrast;
    engine::color_balance() = saved_color_balance;
    reflection_capture_active = false;
    sun_shadows_allowed = shadows_allowed;
    sun_shadows_active = shadows_active;
}

engine::Vector3<float> Main::park_camera_ceiling(Park const* park) const {
    auto const* terrain = park->terrain.get();
    if (terrain == nullptr) {
        return {.x = 0.0f, .y = 10.0f, .z = 0.0f};
    }
    auto const scale = terrain->inverse_vertex_spacing;
    auto const first_x = static_cast<float>((terrain->half_size_x + 30.0) * scale);
    auto const second_x = static_cast<float>((terrain->half_size_x + -30.0) * scale);
    auto const first_z = static_cast<float>((terrain->half_size_z + -30.0) * scale);
    auto const second_z = static_cast<float>((terrain->half_size_z + 30.0) * scale);
    auto const minimum_x = second_x > first_x ? first_x : second_x;
    auto const maximum_x = second_x > first_x ? second_x : first_x;
    auto const minimum_z = second_z > first_z ? first_z : second_z;
    auto const maximum_z = second_z > first_z ? second_z : first_z;
    auto const last_x = terrain->vertex_count_x - 1;
    auto const last_z = terrain->vertex_count_z - 1;
    auto const clamp = [](std::int32_t value, std::int32_t last) { return value > 0 ? (value < last ? value : last) : 0; };
    auto const begin_x = clamp(static_cast<std::int32_t>(std::floor(minimum_x)), last_x);
    auto const begin_z = clamp(static_cast<std::int32_t>(std::floor(minimum_z)), last_z);
    auto const end_x = clamp(static_cast<std::int32_t>(std::ceil(maximum_x)), last_x);
    auto const end_z = clamp(static_cast<std::int32_t>(std::ceil(maximum_z)), last_z);
    if (begin_z > end_z || begin_x > end_x) {
        return {.x = 0.0f, .y = -std::numeric_limits<float>::max(), .z = 0.0f};
    }
    auto highest = -std::numeric_limits<float>::max();
    for (auto z = begin_z;; ++z) {
        for (auto x = begin_x; x != end_x + 1; ++x) {
            engine::Vertex sample;
            terrain->terrain_vertex(x, z, sample, true);
            auto const height = sample.position.y;
            highest = height > highest ? height : highest;
        }
        if (z == end_z) {
            break;
        }
    }
    return {.x = 0.0f, .y = highest + 10.0f, .z = 0.0f};
}

void Main::update() {
    if (!main_loop_ready) {
        return;
    }
    auto const now = engine::System::milliseconds();
    frame_start_milliseconds = static_cast<std::uint32_t>(now);
    view_profiling_enabled() = false;
    if (application_state() == ApplicationState::play && Play::instance() != nullptr) {
        if (Play::instance()->has_open_dialog()) {
            TimeStatistics::instance()->reset();
            view_profiling_enabled() = true;
            TimeStatistics::instance()->interval_start_milliseconds = static_cast<std::uint32_t>(now);
            TimeStatistics::instance()->update(now, PROFILING_REPORT_INTERVAL_MILLISECONDS);
        } else if (Play::instance()->has_modal_overlay()) {
            TimeStatistics::instance()->update(now, PROFILING_REPORT_INTERVAL_MILLISECONDS);
        } else {
            TimeStatistics::instance()->report_elapsed_milliseconds = 0;
        }
    }
    if (!taking_screenshot) {
        ++engine::rendered_frame_count();
    }
    auto* park = rendered_park;
    if (timedemo_statistics != nullptr && application_state() == ApplicationState::play) {
        record_timedemo_frame();
    }
    if (!taking_screenshot && park != nullptr) {
        park->update_rendered(application_state() == ApplicationState::play, redraw_requested);
    }
    if (application_state() == ApplicationState::play) {
        input_activity()->pointer_mode = gui_mouse_captured() ? InputPointerMode::gui : InputPointerMode::play;
        if (!taking_screenshot) {
            Play::instance()->update();
        }
    } else {
        input_activity()->pointer_mode = InputPointerMode::inactive;
    }
    if (!taking_screenshot) {
        main_thread_tasks->run_update_tasks();
        engine::update_video_streams();
    }
    render_frame_parameters = {};
    if (video_export == nullptr) {
        auto* display = engine::head_mounted_display();
        auto clear_color = dark_clear_color_requested() ?0xff443f40u : 0xffffffffu;
        auto const state = application_state();
        auto flags = render_frame_parameters.frame_flags;
        auto apply_sample_offset = true;
        if (display != nullptr) {
            if (clears_to_black_with_head_mounted_display(state)) {
                flags |= engine::RenderFrameFlag::own_clear_color;
                render_frame_parameters.frame_flags = flags;
                clear_color = 0xff000000u;
            }
            render_frame_parameters.clear_color = clear_color;
            render_frame_parameters.sample_offset = {};
            if (state == ApplicationState::editor) {
                auto const size = main_view->size;
                render_frame_parameters.viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
                apply_sample_offset = false;
            } else {
                render_frame_parameters.viewport = {.x = 0, .y = 0, .width = display->gui_width, .height = display->gui_height};
                if (!display->active || display->asynchronous == engine::AsynchronousMode::synchronous) {
                    render_frame_parameters.frame_flags = flags | engine::RenderFrameFlag::stereo | engine::RenderFrameFlag::head_mounted;
                }
            }
        } else {
            if ((state == ApplicationState::loading || state == ApplicationState::entering_play) && loading_image_fills_screen) {
                clear_color = 0xff000000u;
            }
            render_frame_parameters.clear_color = clear_color;
            render_frame_parameters.sample_offset = {};
            auto const size = main_view->size;
            render_frame_parameters.viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
            if (stereo_mode() && state != ApplicationState::editor) {
                render_frame_parameters.frame_flags = flags | engine::RenderFrameFlag::stereo;
            } else if (state == ApplicationState::editor) {
                apply_sample_offset = false;
            }
        }
        if (apply_sample_offset) {
            apply_temporal_sample_offset(&render_frame_parameters);
        }
    }
    if (!view_profiling_enabled()) {
        return;
    }
    auto* statistics = TimeStatistics::instance();
    auto const finished = static_cast<std::uint32_t>(engine::System::milliseconds());
    statistics->accumulate(0, finished - statistics->interval_start_milliseconds);
    statistics->interval_start_milliseconds = finished;
}

void Main::release_loading_view() {
    if (loading_view == nullptr) {
        return;
    }
    loading_view->set_listener(nullptr);
    loading_view->hide();
    loading_view.reset();
}

void Main::hide_menu_background() {
    if (menu_background != nullptr) {
        menu_background->hide();
        menu_background.reset();
    }
}

void Main::release_info_window() {
    if (info_window == nullptr) {
        return;
    }
    info_window->hide();
    info_window.reset();
}

void Main::release_main_window() {
    if (main_window == nullptr) {
        return;
    }
    main_window->hide();
    main_window->main = nullptr;
    main_window.reset();
}

void Main::place_at_head_mounted_depth(engine::gui::Window& window) {
    window.uses_fixed_depth = true;
    window.zoom_enabled = false;
    float const depth = -2.2f;
    window.fixed_depth = depth;
    window.zoom_progress = depth;
    window.zoom = static_cast<double>(0.9f);
}

engine::gui::Window* Main::obtain_loading_view() {
    if (loading_view != nullptr) {
        return loading_view.get();
    }
    auto const head_mounted = head_mounted_mode() && !gui_layout_pending;
    auto const style = head_mounted ? head_mounted_loading_view_style : loading_view_style;
    auto created = engine::gui::create_window(&style);
    loading_view = std::move(created);
    if (head_mounted) {
        place_at_head_mounted_depth(*loading_view);
    }
    if (main_window == nullptr && loading_view == nullptr) {
        return nullptr;
    }
    layout_main_windows();
    return loading_view.get();
}

void Main::finish_occlusion_views() {
    for (auto& buffer : occlusion_buffers) {
        if (buffer.occlusion == nullptr) {
            continue;
        }
        for (auto index = std::size_t{3}; index-- > 0;) {
            if (buffer.views_pending[index] == 1) {
                buffer.occlusion->view_ready_semaphores[index].wait();
            }
            buffer.views_pending[index] = 0;
        }
        buffer.occlusion->clear_object_lists();
    }
}

void Main::on_resize(std::int32_t, std::int32_t, std::int32_t resize_type) {
    if (!main_loop_ready) {
        return;
    }
    if (video_export != nullptr) {
        stop_video_recording();
    }
    if (resize_type == 1) {
        return;
    }
    resize_render_targets();
    layout_main_windows();
    if (application_state() == ApplicationState::editor) {
        engine::gui::GuiLayout layout;
        engine::gui::Rect viewport;
        compute_gui_layout(&layout, &viewport);
        engine::gui::gui_parameters().apply_layout(&layout, &viewport);
        editor_layout_changed(editor_instance.get());
    }
    engine::Renderer::trigger_pending_frame();
}

void Main::on_mouse_click(engine::MouseButton button, engine::gui::ButtonAction action, engine::gui::Point const* position) {
    if (timedemo_statistics != nullptr && application_state() == ApplicationState::play) {
        return;
    }
    if (button == engine::MouseButton::left && action == engine::gui::ButtonAction::pressed) {
        play_click_sound();
        engine::Renderer::instance()->set_boolean(engine::RendererBoolean::report_mouse_outside_window, true);
    }
    auto const state = application_state();
    auto const button_number = static_cast<std::int32_t>(button);
    auto const action_number = static_cast<std::int32_t>(action);
    if (routes_click_to_gui(state)) {
        gui_mouse_click(button_number, action_number, position);
    } else if (state == ApplicationState::editor) {
        editor_instance->mouse_click(button_number, action_number, position);
    } else if (state == ApplicationState::play) {
        if (!taking_screenshot) {
            Play::instance()->mouse_click(button, action, position);
        } else if (poster_screenshot != nullptr) {
            gui_mouse_click(button_number, action_number, position);
        }
    }
    if (button != engine::MouseButton::left || action != engine::gui::ButtonAction::released) {
        return;
    }
    engine::Renderer::instance()->set_boolean(engine::RendererBoolean::report_mouse_outside_window, false);
}

void Main::on_activated() {
    input_activity()->reset();
    if (!mutable_settings()->auto_check_for_updates) {
        return;
    }
    std::time_t now = 0;
    std::time(&now);
    auto* current = mutable_settings();
    if (!current->auto_check_for_updates_has_last_time) {
        current->auto_check_for_updates_has_last_time = true;
        current->auto_check_for_updates_last_time = now;
        return;
    }
    auto const last = current->auto_check_for_updates_last_time;
    auto const elapsed = static_cast<std::int64_t>(static_cast<std::uint64_t>(now) - static_cast<std::uint64_t>(last));
    if (now >= last && elapsed < 604801) {
        return;
    }
    current->auto_check_for_updates_last_time = now;
    if (!check_for_updates(true)) {
        return;
    }
    engine::Renderer::instance()->quit(0);
}

void Main::render(engine::RendererContext* context) {
    if (!main_loop_ready) {
        return;
    }
    auto* park = rendered_park;
    auto const state = application_state();
    if (state == ApplicationState::play) {
        Play::instance()->on_pre_paint_after_sync_compute_pre_camera(context, &render_frame_parameters);
    } else if (state == ApplicationState::editor) {
        editor_instance->prepare_render(context);
    }
    if (park != nullptr) {
        park->prepare_render(context);
        if (view_profiling_enabled()) {
            auto* statistics = TimeStatistics::instance();
            auto const now = static_cast<std::uint32_t>(engine::System::milliseconds());
            statistics->accumulate(13, now - statistics->interval_start_milliseconds);
            statistics->interval_start_milliseconds = now;
        }
    }
    auto play_rendered = false;
    auto const frame_state = application_state();
    if (frame_state == ApplicationState::loading || frame_state == ApplicationState::entering_play) {
        render_loading_screen(Park::instance());
    } else if (frame_state == ApplicationState::play && !taking_screenshot) {
        Play::instance()->render_frame(&render_frame_parameters);
        play_rendered = true;
    }
    engine::brightness() = screen_fade_level();
    switch (screenshot_request) {
    case ScreenshotRequest::screenshot: {
        auto const size = main_view->size;
        auto const render_size = main_view->render_size;
        take_screenshot(context, &size, &render_size);
        screenshot_request = ScreenshotRequest::none;
        break;
    }
    case ScreenshotRequest::poster:
        if (auto* poster = poster_screenshot.get(); poster != nullptr) {
            auto const render_size = main_view->render_size;
            if (poster->tile_size.width == render_size.width && poster->tile_size.height == render_size.height) {
                render_poster_tile(context, poster);
            } else {
                poster->tile_size_mismatch = true;
            }
        }
        break;
    case ScreenshotRequest::cube_map:
        take_cube_map_screenshot(context, nullptr, nullptr, false);
        screenshot_request = ScreenshotRequest::none;
        break;
    default:
        break;
    }
    if (auto* views = play_views_instance(); views != nullptr && head_mounted_main_menu != nullptr) {
        auto const* camera_state = &views->camera_setup;
        auto* service = &engine::engine_time();
        if (application_state() == ApplicationState::menu) {
            service->update(0.0, false, false, true);
        }
        render_main_menu_holder(head_mounted_main_menu.get(),static_cast<float>(service->frame_duration), camera_state);
    }
    main_thread_tasks->run_render_tasks(context);
    if (auto* video = video_export.get(); video != nullptr && application_state() == ApplicationState::play) {
        auto const phase = video->frame_phase;
        auto const next_phase = phase + 1 >= video->frame_cycle_length ? 0 : phase + 1;
        video->frame_phase = next_phase;
        if (phase < video->blur_sample_count) {
            if (next_phase > 1) {
                return;
            }
            auto* frame_buffer = video->preview_frame_buffer.get();
            if (frame_buffer == nullptr || !video->shows_preview) {
    return;
            }
            engine::gui::Rect const rectangle = {.x = 0, .y = 0, .width = frame_buffer->width, .height = frame_buffer->height};
            context->present_to_head_mounted_display(frame_buffer, engine::MirrorMode::fit, 0, true, rectangle);
            return;
        }
    }
    commit_sound_listener();
    if (!taking_screenshot && park != nullptr) {
        if (auto helper = engine::reflection_cube_map_helper().lock(); helper != nullptr) {
            if (!skips_cube_map_in_state(application_state())) {
                auto const* editor = editor_instance.get();
                if (editor == nullptr || !editor->skips_reflection_cube_map) {
                    update_reflection_cube_map(context, park, helper.get());
                }
            }
        }
    }
    if (video_export != nullptr) {
        auto const render_size = main_view->render_size;
        render_video_frame(context, &render_size);
    } else {
        render_scene(context, &render_frame_parameters, play_rendered, false, RenderTarget::main_view);
    }
    finish_head_mounted_frame();
    if (auto helper = engine::frame_render_helper().lock(); helper != nullptr) {
        helper.get()->run();
    }
    if (application_state() == ApplicationState::play) {
        if (auto* play = Play::instance(); play != nullptr && play->exit_request != PlayExitRequest::none) {
            auto const request = play->exit_request;
            leave_play();
            if (request == PlayExitRequest::editor) {
                enter_edit();
            } else {
                show_main_menu();
            }
        }
    }
}

void Main::render_loading_screen(Park* park) {
    if (park != nullptr && loading_preview_textures == nullptr) {
        auto const& image = loading_image_path(*park);
        if (image.text.empty()) {
            return;
        }
        engine::JobState job;
        bool fills_screen = false;
        prepare_loading_screen(&job, &image, &fills_screen);
    }
    if (loading_preview_textures == nullptr) {
        return;
    }
    auto* view = obtain_loading_view();
    view->set_listener(nullptr);
    view->show();
    obtain_loading_view()->set_listener(loading_preview_textures.get());
}

void Main::record_timedemo_frame() {
    auto const now_milliseconds = static_cast<std::uint32_t>(engine::System::milliseconds());
    auto* const statistics = timedemo_statistics.get();
    auto const start_milliseconds = statistics->start_milliseconds;
    auto const now_nanoseconds = engine::System::profiling_clock_nanoseconds();
    auto const frame_microseconds = static_cast<std::uint32_t>(engine::System::nanoseconds_to_microseconds(now_nanoseconds - statistics->start_nanoseconds));
    statistics->frame_microseconds.emplace_back(frame_microseconds);
    auto const elapsed_milliseconds = now_milliseconds - start_milliseconds;
    std::sort(statistics->frame_microseconds.begin(), statistics->frame_microseconds.end());
    auto const* const samples = statistics->frame_microseconds.data();
    auto const last_index = static_cast<std::uint64_t>(statistics->frame_microseconds.size()) - 1;
    auto const last_index_double = static_cast<double>(last_index);
    auto const median_offset = static_cast<std::int32_t>(last_index_double * 0.5 + 0.5);
    auto const median_index = std::min(static_cast<std::uint64_t>(static_cast<std::int64_t>(median_offset)), last_index);
    auto const point_one_percent_offset = static_cast<std::int64_t>(0.999 * last_index_double + 0.5);
    auto const one_percent_offset = static_cast<std::int64_t>(0.99 * last_index_double + 0.5);
    auto const point_one_percent_index =
        std::min(static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(point_one_percent_offset))), last_index);
    auto const one_percent_index =
        std::min(static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(one_percent_offset))), last_index);
    auto const point_one_percent_microseconds = samples[point_one_percent_index];
    auto const one_percent_microseconds = samples[one_percent_index];
    auto const median_microseconds = samples[median_index];
    statistics->start_nanoseconds = now_nanoseconds;
    statistics->frame_count = statistics->frame_count + 1;
    auto const frame_count = statistics->frame_count;
    auto const average_frames = (static_cast<double>(frame_count) / static_cast<double>(elapsed_milliseconds)) * 1000.0;
    auto const average_fps = now_milliseconds == start_milliseconds ? 0.0 : average_frames;
    auto const median_fps = frames_per_second(median_microseconds);
    auto const one_percent_fps = frames_per_second(one_percent_microseconds);
    auto const point_one_percent_fps = frames_per_second(point_one_percent_microseconds);
    if (elapsed_milliseconds < 0x2bf20u) {
        auto const progress = static_cast<float>(elapsed_milliseconds) / 180000.0f * 100.0f;
        auto const rounded = static_cast<std::int32_t>(progress + (!(progress >= 0.0f) ? -0.49999988f : 0.5f));
        MainCommandQueue::instance()->push_message_options();
        auto* const queue = MainCommandQueue::instance();
        queue->options[static_cast<std::size_t>(queue->options_depth)].log_message = cleared_message_option_flag;
        MainCommandQueue::instance()->post_message_format("Time Demo %d%% Completed | FPS: Avg: %.2f, Median: %.2f, 1%%Low: %.2f, 0.1%%Low: %.2f | Total Frames: %d", rounded, average_fps, median_fps, one_percent_fps,
                                                           point_one_percent_fps, static_cast<std::int32_t>(frame_count));
        auto* const message_queue = MainCommandQueue::instance();
        auto const remaining_depth = message_queue->options_depth - 1;
        if (remaining_depth >= 0) {
            message_queue->options_depth = remaining_depth;
        }
        return;
    }
    engine::Renderer::instance()->log_frame_statistics();
    engine::FilePath path(application_data_path());
    path.append_component("timedemo.txt");
    auto file = engine::open_normal_file(path);
    if (file != nullptr) {
        std::vector<std::string> previous_lines;
        if (file->open_for_reading()) {
            while (true) {
                auto const position = file->tell();
                std::string line;
                file->read_line(line);
                if (file->tell() == position) {
                    break;
                }
                previous_lines.push_back(line);
            }
            file->close();
        }
        if (file->open_for_writing()) {
            std::string result_line;
            std::string renderer_name;
            engine::format_text(result_line, "Frames: %d | FPS: Avg: %.2f, Median: %.2f, 1%%Low: %.2f, 0.1%%Low: %.2f", static_cast<std::int32_t>(frame_count), average_fps, median_fps, one_percent_fps,
                              point_one_percent_fps);
            std::printf("Frames: %d\n", static_cast<std::int32_t>(frame_count));
            auto* const park = Park::instance();
            if (park != nullptr && !park->park_file().text.empty()) {
                result_line.append(", ");
                std::string park_text;
                park->park_file().get_text(park_text);
                result_line.append(park_text);
            }
            result_line.append(", ");
            engine::Renderer::instance()->get_name(engine::RendererName::short_name, &renderer_name);
            result_line.append(renderer_name);
            result_line.push_back('\n');
            for (auto const& previous_line : previous_lines) {
                file->write_string(previous_line, false);
                std::array<char, 2> line_break = {'\r', '\n'};
                file->write(line_break.data(), 1, line_break.size());
            }
            file->write_text(result_line.c_str(), false);
            file->close();
        }
    }
    timedemo_statistics.reset();
}

namespace {
constexpr std::int32_t TEXTURE_LIMIT_ENGINE_VALUE = 5;

constexpr float VOLUME_SCALE = 65535.0f;
}

void Main::apply_sound_settings() {
    auto* const layer = engine::SoundLayer::instance();
    if (layer == nullptr) {
        return;
    }
    auto const* current = settings();
    engine::SoundLockScope scope;
    layer->set_master_gains(scope.lock, {
                                            .effects = static_cast<float>(current->sound_volume) / VOLUME_SCALE,
                                            .music = static_cast<float>(current->music_volume) / VOLUME_SCALE,
                                        });
    layer->set_switch(scope.lock, engine::SoundLayerSwitch::environment_effects, current->sound_eax);
}

void Main::apply_settings() {
    auto const head_mounted = head_mounted_mode();
    apply_unit_system();
    apply_sound_settings();
    auto const* current = settings();
    if (auto const level = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int8_t>(current->lod_distance))); level <= 4) {
        auto const distance = level_of_detail_distances()[level];
        level_of_detail_offset = 0.0f;
        level_of_detail_distance() = distance;
    }
    if (auto* renderer = engine::Renderer::instance(); renderer != nullptr) {
        auto const vertical_sync = !head_mounted && current->vertical_sync;
        engine::RendererContextLock const lock(renderer);
        lock.context->set_boolean(engine::RendererContextBoolean::vertical_sync, vertical_sync);
        lock.context->apply_settings();
        lock.context->set_texture_filtering(static_cast<std::int8_t>(settings()->texture_filter));
        renderer->set_frame_latency_mode(engine::FrameLatencyMode::single_buffered);
    }
    if (head_mounted) {
        apply_virtual_reality_vignette();
    }
    engine::RenderOptions::instance().bloom_intensity = 1.0f;
    engine::set_engine_value(3, 1);
    std::int32_t reduction = 1;
    std::int32_t limit = 1;
    if (auto const resolution = static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int8_t>(settings()->texture_resolution)));
        resolution <= 2) {
        reduction = texture_resolution_reductions()[resolution];
        limit = texture_resolution_limits()[resolution];
    }
    engine::set_engine_value(4, reduction);
    engine::set_engine_value(TEXTURE_LIMIT_ENGINE_VALUE, limit);
    std::int32_t const filter = settings()->texture_filter;
    auto const maximum = maximum_texture_filter();
    auto const clamped = filter == 0 ? 0 : (filter < maximum ? filter : maximum);
    mutable_settings()->texture_filter = static_cast<std::uint8_t>(clamped);
    engine::set_engine_value(6, clamped);
    engine::set_engine_option(engine::EngineOption::bloom, head_mounted ? settings()->bloom_effect_vr : settings()->bloom_effect);
    set_font_smoothing(settings()->font_smoothing_enabled);
    engine::gui::ScrollView::smoothing_time = std::array{0.0f, 0.06f, 0.12f, 0.2f}[static_cast<std::size_t>(settings()->smooth_scrolling)];
    if (set_gui_theme(settings()->gui_theme) && menu_background != nullptr) {
        show_menu_background();
    }
    apply_interface_scale();
}

void Main::apply_interface_scale() {
    if (!set_gui_scale(settings()->interface_scale)) {
        return;
    }
    if (auto* window = info_window.get(); window != nullptr) {
        auto const visible = window->shown && !window->fading_out;
        window->hide();
        info_window.reset();
        if (visible) {
            if (info_window == nullptr) {
                info_window.reset(new InfoDialog());
            }
            info_window->show();
        }
    }
    if (help_window_visible()) {
        close_help_window();
        HelpBrowser::recreate_window();
        HelpBrowser::open_page("index.html");
    } else {
        HelpBrowser::recreate_window();
    }
    if (editor_instance != nullptr) {
        engine::gui::GuiState::instance()->deferred_calls.push_back([] {
            if (auto* const editor = editor_instance.get(); editor != nullptr) {
                editor->recreate_windows();
            }
        });
    }
    auto const main_menu_visible =
        main_window != nullptr && main_window->shown && !main_window->fading_out;
    release_main_window();
    auto const park_open = Park::instance() != nullptr;
    auto* window = main_gui();
    window->set_view_visible("nl2.main.close", park_open);
    if (!main_menu_visible || (window->shown && !window->fading_out)) {
        return;
    }
    window->show();
}

void Main::on_renderer_ready() {
    auto* renderer = engine::Renderer::instance();
    auto* tasks = main_thread_tasks.get();
    tasks->mutex.acquire();
    tasks->accepting = true;
    tasks->mutex.release();
    if (!renderer_supports_antialiasing(renderer, mutable_settings()->fsaa, nullptr)) {
        mutable_settings()->fsaa = AntialiasingMode::smaa_1x;
    }
    antialiasing_modes_supported = {};
    multisampling_supported = false;
    if (renderer_supports_antialiasing(renderer, AntialiasingMode::msaa_2x, nullptr)) {
        antialiasing_modes_supported[0] = true;
    }
    if (renderer_supports_antialiasing(renderer, AntialiasingMode::msaa_4x, nullptr)) {
        antialiasing_modes_supported[1] = true;
    }
    if (renderer_supports_antialiasing(renderer, AntialiasingMode::msaa_8x, nullptr)) {
        antialiasing_modes_supported[2] = true;
    }
    multisampling_supported = antialiasing_modes_supported[0] || antialiasing_modes_supported[1] || antialiasing_modes_supported[2];
    auto const options = sound_device_options();
    std::string device = mutable_settings()->openal_device;
    std::string opened_device;
    sound_device_overridden = false;
    if (device.empty()) {
        device = "OpenAL Soft";
    }
    if (auto* layer = engine::SoundLayer::instance(); layer != nullptr) {
        auto const opened = layer->open(device, opened_device, &options.flags);
        auto const overridden = sound_device_overridden;
        if (opened) {
            if (!overridden) {
                mutable_settings()->openal_device = *&layer->name();
            }
        } else if (overridden == 0) {
            mutable_settings()->openal_device.clear();
        }
    }
    renderer->create_controller_input();
    auto* input = renderer->controller_input.get();
    if (input == nullptr) {
        return;
    }
    if (!input->uses_direct_input) {
        engine::log_at_level(engine::LogLevel::notice)("Using XInput\n");
    }
    input->start();
}

SoundDeviceOptions Main::sound_device_options() {
    auto const* settings = mutable_settings();
    auto const quality = engine::head_mounted_display() != nullptr ? settings->sound_hrtf_vr : settings->sound_hrtf;
    SoundDeviceOptions options;
    if (quality == engine::HrtfMode::on) {
        options.flags = engine::SoundOpenRequestFlag::hrtf_on;
    } else if (quality == engine::HrtfMode::off) {
        options.flags = engine::SoundOpenRequestFlag::hrtf_off;
    }
    return options;
}

std::unique_ptr<Main>& Main::instance_owner() {
    static std::unique_ptr<Main> instance;
    return instance;
}

Main* Main::instance() {
    return instance_owner().get();
}

namespace {
std::uint8_t head_mounted_quit_requested = 0;

std::uint32_t main_timer_last_time = 0;

std::uint8_t main_timer_started = 0;

constexpr std::int32_t audio_device_lost_event = 4;

constexpr std::int32_t quit_requested_event = 3;

constexpr std::int32_t recenter_requested_event = 2;
}

void Main::on_timer(std::uint32_t time) {
    auto animated = false;
    if ((main_timer_started & 1) == 0) {
        main_timer_started = 1;
        main_timer_last_time = time;
    } else {
        auto const previous = main_timer_last_time;
        main_timer_last_time = time;
        if (previous != time) {
            animated = engine::advance_level_of_detail_fades(static_cast<float>(time - previous) * 0.001f);
        }
    }
    if (engine::finish_pending_texture_jobs() || animated) {
        auto* editor = editor_instance.get();
        if (editor != nullptr && !editor->skips_reflection_cube_map &&
            application_state() == ApplicationState::editor) {
            editor->commit_pending_changes();
            editor->refresh_panels();
        } else {
            engine::Renderer::trigger_pending_frame();
        }
    }
    if (auto* display = engine::head_mounted_display(); display != nullptr) {
        auto const event = display->poll_event();
        if (event == audio_device_lost_event) {
            if (auto* layer = engine::SoundLayer::instance(); layer != nullptr) {
                layer->reopen_device(nullptr, nullptr, 2000);
            }
        } else if (event == quit_requested_event) {
            if (auto* renderer = engine::Renderer::instance(); renderer != nullptr && (head_mounted_quit_requested & 1) == 0) {
                head_mounted_quit_requested = 1;
                renderer->quit(0);
            }
        } else if (event == recenter_requested_event && timedemo_statistics == nullptr) {
            if (auto* recentered = engine::head_mounted_display(); recentered != nullptr) {
                recentered->recenter();
                if (auto* views = play_views_instance(); views != nullptr) {
                    views->reset_view_pitches();
                }
            }
        }
    }
    if (application_state() != ApplicationState::play) {
        poll_input_activity();
    }
    input_activity()->update(time, head_mounted_main_menu.get());
    if (recenter_hint_phase != RecenterHintPhase::due) {
        return;
    }
    recenter_hint_phase = RecenterHintPhase::shown;
    show_recenter_hint();
}

void Main::show_menu_background() {
    hide_menu_background();
    auto const head_mounted = head_mounted_mode() && !gui_layout_pending;
    auto const style = head_mounted ? head_mounted_menu_background_style : menu_background_style;
    menu_background.reset(new MenuBackground(&style, engine::head_mounted_display() == nullptr));
    if (head_mounted) {
        place_at_head_mounted_depth(*menu_background);
    }
    layout_main_windows();
    menu_background->show();
}

namespace {
constexpr std::size_t SHADER_MODE_COUNT = 3;

void release_occlusion_buffer(SoftwareOcclusionBufferState& buffer) {
    buffer.occlusion.reset();
    buffer.final_entity_extra_data_slot.reset();
    buffer.reflection_entity_extra_data_slot.reset();
    buffer.refraction_entity_extra_data_slot.reset();
    buffer.coverage_buffer.reset();
}
}

void Main::release_light_shaders(std::size_t index) {
    auto& objects = renderer_objects;
    objects.sun_ignore_shadows_shaders[index].reset();
    objects.sun_without_shadows_shaders[index].reset();
    objects.sun_with_shadows_shaders[index][0].reset();
    objects.sun_with_shadows_shaders[index][1].reset();
    objects.point_light_inside_shaders[index].reset();
    objects.point_light_outside_shaders[index].reset();
    context->spot_light_outside_volumes[index].clear();
    context->spot_light_inside_volumes[index].clear();
    context->spot_light_cookie_outside_volumes[index].clear();
    context->spot_light_cookie_inside_volumes[index].clear();
    context->spot_light_shadow_outside_volumes[index].clear();
    context->spot_light_shadow_inside_volumes[index].clear();
    context->spot_light_shadow_cookie_outside_volumes[index].clear();
    context->spot_light_shadow_cookie_inside_volumes[index].clear();
    for (auto& volume : context->projected_decal_volumes[index]) {
        volume.clear();
    }
    objects.fog_shaders[index].reset();
    objects.cube_fog_shaders[index].reset();
    objects.ground_fog_shaders[index].reset();
}

Main::~Main() {
    ASSERT(video_export == nullptr);
    main_thread_tasks.reset();
    timedemo_statistics.reset();
    loading_preview_textures.reset();
    occlusion_buffers[1].coverage_buffer.reset();
    occlusion_buffers[1].occlusion.reset();
    occlusion_buffers[0].coverage_buffer.reset();
    occlusion_buffers[0].occlusion.reset();
    poster_screenshot.reset();
    head_mounted_main_menu.reset();
    shadow_rotation_disc_texture.reset();
    particle_lighting.reset();
    caustics_manager.reset();
    hdr_helper.reset();
    alternate_view.reset();
    main_view.reset();
    update_timer.reset();
    loading_view.reset();
    info_window.reset();
    main_window.reset();
    context.reset();
}

void Main::on_renderer_pre_destroy() {
    if (auto* const input = engine::Renderer::instance()->controller_input.get(); input != nullptr) {
        input->stop_polling_thread();
    }
    ASSERT(video_export == nullptr);
    hide_menu_background();
    head_mounted_main_menu.reset();
    poster_screenshot.reset();
    hdr_helper.reset();
    caustics_manager.reset();
    particle_lighting.reset();
    if (Park::instance() != nullptr) {
        engine::JobState job;
        unload_park(job);
    }
    release_info_window();
    release_main_window();
    release_loading_view();
    if (update_timer != nullptr) {
        engine::gui::unregister_timer(update_timer.get());
        update_timer.reset();
    }
    main_thread_tasks->mutex.acquire();
    main_thread_tasks->accepting = false;
    main_thread_tasks->mutex.release();
    main_thread_tasks->discard_pending_tasks();
    shutdown_user_interface();
    release_park_session_globals();
    flush_pending_effect_callbacks();
    if (auto* const layer = engine::SoundLayer::instance(); layer != nullptr) {
        layer->close();
    }
    context->release_global_material_shaders();
    PointedObject::instance().release();
    renderer_objects.vr_dot_shader.reset();
    renderer_objects.light_halo_shader.reset();
    renderer_objects.halo_texture.reset();
    context->park_loaded_listener.reset();
    renderer_objects.bounding_box_shader.reset();
    renderer_objects.bounding_box_on_top_shader.reset();
    context->occlusion_queries.release_renderer_objects();
    renderer_objects.clear_depth_shader.reset();
    shadow_rotation_disc_texture.reset();
    for (std::size_t index = 0; index < SHADER_MODE_COUNT; ++index) {
        context->point_light_outside_volumes[index].clear();
        context->point_light_inside_volumes[index].clear();
        release_light_shaders(index);
    }
    for (std::size_t index = 0; index < SHADER_MODE_COUNT; ++index) {
        renderer_objects.resolve_depth_shaders[index].reset();
        renderer_objects.msaa_edge_detection_shaders[index].reset();
    }
    for (auto& shader : renderer_objects.tone_mapping_shaders) {
        shader.reset();
    }
    renderer_objects.motion_vector_modulus_shader.reset();
    renderer_objects.static_motion_vectors_shader.reset();
    sun_shadows_allowed = false;
    sun_shadows_active = false;
    main_view.reset();
    release_occlusion_buffer(occlusion_buffers[0]);
    release_occlusion_buffer(occlusion_buffers[1]);
}

Main::Main() {
    context = std::make_unique<MainContext>();
    hdr_helper = nullptr;
    video_export = nullptr;
    taking_screenshot = false;
    virtual_reality_mode = VirtualRealityMode::automatic;
    redraw_requested = true;
    play_redraw_requested = false;
    sun_shadows_enabled = false;
    sun_shadows_allowed = false;
    sun_shadows_active = false;
    reflection_capture_active = false;
    loading_image_missing = false;
    loading_image_fills_screen = false;
    render_targets_recreate_requested = false;
    renderer_objects_created = false;
    main_loop_ready = false;
    antialiasing_modes_supported = {};
    multisampling_supported = false;
    scene_resolve_pending = false;
    head_mounted_display_present = false;
    temporal_sample_counter = 0;
    main_thread_tasks = std::make_unique<MainThreadTasks>();
    screenshot_request = ScreenshotRequest::none;
    renderer_type = engine::RendererBackend::automatic;
    recenter_hint_phase = RecenterHintPhase::not_requested;
    last_mouse_move_milliseconds = 0;
}

namespace {
constexpr std::uint32_t editor_view_mouse_mode = 0;

void set_throttled(bool enabled) {
    engine::SoundLayer* lock = nullptr;
    try {
        engine::SoundLayer::instance()->set_switch(lock, engine::SoundLayerSwitch::throttled, enabled);
    } catch (...) {
        if (lock != nullptr) {
            lock->unlock();
        }
        throw;
    }
    if (lock != nullptr) {
        lock->unlock();
    }
}
}

void Main::enter_editor() {
    if (engine::gui::GuiState::instance()->has_dialog_window()) {
        return;
    }
    if (head_mounted_mode()) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal(application_name, "Editor cannot be used in HMD VR mode", &buttons);
        return;
    }
    if (stereo_mode()) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
        engine::gui::MessageDialog::show_modal(application_name, "Editor cannot be used in Stereo 3D mode", &buttons);
        return;
    }
    hide_main_menu();
    enter_edit();
}

void Main::enter_edit() {
    engine::leveled_log()(engine::LogLevel::detail, "%s", "enterEditor\n");
    play_from_editor = false;
    set_gui_mouse_mode(editor_view_mouse_mode);
    auto* const park = Park::instance();
    if (park != nullptr) {
        park->prepare_for_play();
        if (auto* const weather = park->weather.get(); weather != nullptr) {
            weather->set_rain_intensity(0.0f);
            weather->set_snow_intensity(0.0f);
            weather->update_particle_systems();
        }
        if (auto* const day_sim = park->day_sim.get(); day_sim != nullptr) {
            day_sim->fixed_date_and_time = true;
        }
        park->update_rendered(false, true);
        for (auto const& coaster : park->coasters) {
            coaster->reset_for_edit();
        }
    }
    engine::gui::GuiLayout layout;
    engine::gui::Rect viewport;
    compute_gui_layout(&layout, &viewport);
    engine::gui::gui_parameters().apply_layout(&layout, &viewport);
    if (editor_instance == nullptr) {
        engine::JobState job;
        editor_instance = std::make_unique<Editor>(&job);
        editor_instance->initialize(&job, park);
    }
    application_state() = ApplicationState::editor;
    resize_render_targets();
    redraw_requested = true;
    set_throttled(true);
}

void Main::leave_edit() {
    engine::leveled_log()(engine::LogLevel::detail, "%s", "leaveEditor\n");
    set_throttled(false);
    application_state() = ApplicationState::idle;
    if (editor_instance != nullptr) {
        editor_instance->shutdown();
        editor_instance.reset();
        engine::engine_time().mode = engine::TimeServiceMode::stopped;
        if (Park::instance() != nullptr && park_package == nullptr) {
            play_from_editor = true;
        }
    }
    engine::gui::trim_released_textures(true);
    engine::release_unused_aligned_memory();
    resize_render_targets();
    update_park_start_view(Park::instance());
}

engine::IntrusivePointer<MainButton> Main::create_button(engine::JobState& job, char const* normal, char const* hover, char const* pressed, bool transparent) {
    engine::IntrusivePointer<MainButton> button{new MainButton()};
    if (transparent) {
        button->set_opaque(false);
    }
    engine::FilePath const normal_path(normal);
    engine::FilePath const hover_path(hover);
    engine::FilePath const pressed_path(pressed);
    button->load_images(job, normal_path, hover_path, pressed_path);
    return button;
}

void Main::insert_button(engine::gui::Window* window, char const* identifier, engine::IntrusivePointer<MainButton> const button) {
    engine::RefObject* const view = button.get();
    window->replace_view(identifier, &view, true, true, true);
}

engine::gui::Window* Main::main_gui() {
    if (main_window != nullptr) {
        return main_window.get();
    }
    engine::JobState job;
    auto* created = new MainWindow();
    main_window.reset(created);
    main_window->load(job, this);
    auto* window = main_window.get();
    auto const close = create_button(job, "base:data/gui/main/close_button1.png", "base:data/gui/main/close_button2.png", "base:data/gui/main/close_button3.png", true);
    insert_button(window, "nl2.main.close", close);
    layout_main_windows();
    return main_window.get();
}

namespace {
using engine::LightEntity;

using engine::MainView;

using engine::RendererContext;

using engine::Vector3;

using engine::Vector4;

using engine::ViewState;

constexpr std::uint32_t UNDERWATER_RENDER_FLAG_SHIFT = 11;

constexpr auto full_screen_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;

constexpr std::uint32_t ENTITY_PARAMETER_COUNT = 4;

constexpr std::int32_t NORMAL_TEXTURE_SLOT = 0x2f;

constexpr std::int32_t ALBEDO_TEXTURE_SLOT = 0x30;

constexpr std::int32_t MATERIAL_TEXTURE_SLOT = 0x31;

constexpr std::int32_t DEPTH_TEXTURE_SLOT = 0x32;

constexpr std::int32_t OCCLUSION_TEXTURE_SLOT = 0x33;

constexpr std::int32_t SHADOW_TEXTURE_SLOT = 0x34;

constexpr std::size_t SHADOW_MAP_TEXTURE_SLOT = 13;

constexpr std::int32_t COOKIE_TEXTURE_SLOT = 0x35;

constexpr std::int32_t EMISSION_TEXTURE_SLOT = 0x36;

constexpr std::int32_t ROTATION_DISC_TEXTURE_SLOT = 0x37;

constexpr std::int32_t SKY_FIRST_TEXTURE_SLOT = 0x38;

constexpr std::int32_t SKY_SECOND_TEXTURE_SLOT = 0x39;

constexpr std::int32_t ATTENUATION_LOOKUP_SLOT = 9;

constexpr std::int32_t CUBE_FOG_SOURCE_SLOT = 8;

constexpr std::int32_t RELEASED_TEXTURE_COUNT = 0xb;

constexpr std::size_t INVERSE_SIZE_PARAMETER_INDEX = 4;

constexpr std::size_t FRUSTUM_POINTS_PARAMETER_INDEX = 13;

struct LitScene {
    Main& main;
    RendererContext* context;
    Park* park;
    std::int32_t variant;
    MainView* view;
    ViewState* view_state;
    engine::LightRenderLists* lights;
    LitPassFlag flags;
    CausticsManager* caustics;
    std::array<Vector4<float>, 32>& parameters;
    std::array<Vector4<float>, 3> unprojection;
};

void draw_full_screen(LitScene& scene, engine::Shader* shader) {
    auto const flags = full_screen_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(scene.context, shader, &flags);
    engine::gui::Size const size = scene.view->size;
    draw->draw_fullscreen_triangle(scene.view_state->viewport.size(), size, &scene.view_state->viewport);
    engine::end_dynamic_draw(draw);
}

Vector4<float> view_space_direction(LightEntity const& light) {
    auto const direction = Vector4<float>{.x = light.direction.x, .y = light.direction.y, .z = light.direction.z, .w = light.direction_w};
    return engine::SceneMatrixState::instance().matrices.model_view * direction;
}

void write_spot_parameters(LitScene& scene, LightEntity const& light, float fade) {
    scene.parameters[5] = view_space_direction(light);
    scene.parameters[6] = {.x = light.scaled_color.x, .y = light.scaled_color.y, .z = light.scaled_color.z, .w = fade};
    scene.parameters[7] = light.attenuation;
    Vector3<float> rotated;
    engine::rotate_vector_matrix4x4_dispatched(engine::SceneMatrixState::instance().matrices.model_view, light.size, rotated);
    scene.parameters[8] = {.x = rotated.x, .y = rotated.y, .z = rotated.z, .w = light.cone_cosine};
}

void write_shadow_matrix(LitScene& scene, LightEntity const& light) {
    engine::Matrix4x4<float> product;
    engine::multiply_matrix4x4_dispatched(light.shadow_texture_matrix, engine::SceneMatrixState::instance().matrices.inverse_model_view, product);
    auto const& columns = product.columns;
    scene.parameters[9] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
    scene.parameters[10] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
    scene.parameters[11] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
    scene.parameters[12] = {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w};
}

void bind_shadow_map(LightEntity const& light) {
    auto const slot = static_cast<std::uint32_t>(light.shadow_slot);
    auto const texture = slot < engine::GLOBAL_TEXTURE_COUNT ? engine::RendererLightState::instance().global_textures[slot] : nullptr;
    engine::RendererLightState::instance().global_textures[SHADOW_MAP_TEXTURE_SLOT] = texture;
    auto const* const pointee = texture.get();
    engine::mutable_soft_shadow_resolution() = pointee != nullptr ? pointee->size.width : 0;
    engine::set_global_texture(SHADOW_TEXTURE_SLOT, texture);
}

void bind_cookie(LightEntity const& light, std::int32_t slot) {
    engine::set_global_texture(slot, light.cookie_texture);
}

enum class SpotKind {
    plain,
    cookie,
    shadow,
    shadow_cookie,
};

void draw_spot_lights(LitScene& scene, std::vector<LightEntity*> const& list, PointLightVolume& volume, SpotKind kind) {
    if (list.empty()) {
        return;
    }
    if (kind != SpotKind::plain) {
        auto request = engine::MatrixStateBit::inverse_model_view;
        engine::update_matrix_state(request);
    }
    for (auto* const light : list) {
        auto fade = 0.0f;
        if ((kind == SpotKind::shadow || kind == SpotKind::shadow_cookie) && has_flag(scene.flags, LitPassFlag::final_pass)) {
            fade = light->shadow_fade;
        }
        write_spot_parameters(scene, *light, fade);
        if (kind != SpotKind::plain) {
            write_shadow_matrix(scene, *light);
        }
        if (kind == SpotKind::cookie) {
            bind_cookie(*light, SHADOW_TEXTURE_SLOT);
        }
        if (kind == SpotKind::shadow || kind == SpotKind::shadow_cookie) {
            bind_shadow_map(*light);
        }
        if (kind == SpotKind::shadow_cookie) {
            bind_cookie(*light, COOKIE_TEXTURE_SLOT);
        }
        light->bounding_object.frustum.write_corner_points(std::span(scene.parameters).subspan<FRUSTUM_POINTS_PARAMETER_INDEX, 8>());
        engine::submit_index_slice(volume.input_layout.get(), &volume.index_slice, nullptr, 0);
        volume.shader->flush_if_pending(scene.context);
    }
}

void submit_point_lights(std::vector<LightEntity*> const& list, PointLightVolume& volume) {
    for (auto* const light : list) {
        auto const parameters = engine::take_entity_parameters(ENTITY_PARAMETER_COUNT);
        auto& values = parameters->values;
        values[0] = view_space_direction(*light);
        values[1] = {.x = light->scaled_color.x, .y = light->scaled_color.y, .z = light->scaled_color.z, .w = 0.0f};
        values[2] = light->attenuation;
        values[3] = {.x = light->direction.x, .y = light->direction.y, .z = light->direction.z, .w = light->radius};
        engine::submit_index_slice(volume.input_layout.get(), &volume.index_slice, parameters.get(), 0);
    }
}

void prepare_up_direction(LitScene& scene) {
    Vector3<float> const up = {.x = 0.0f, .y = 1.0f, .z = 0.0f};
    Vector3<float> rotated;
    engine::rotate_vector_matrix4x4_dispatched(engine::SceneMatrixState::instance().matrices.model_view, up, rotated);
    auto const length = std::sqrt(rotated.x * rotated.x + rotated.y * rotated.y + rotated.z * rotated.z);
    Vector3<float> normalized = {};
    if (!(length < 0x1p-22f)) {
        auto const inverse = 1.0f / length;
        normalized = {.x = rotated.x * inverse, .y = rotated.y * inverse, .z = rotated.z * inverse};
    }
    scene.parameters[3] = {.x = normalized.x, .y = normalized.y, .z = normalized.z, .w = 1.0f};
}

void bind_occlusion_texture(LitScene& scene) {
    if (has_flag(scene.flags, LitPassFlag::ambient_occlusion)) {
        auto const* const state = scene.view->ambient_occlusion->state.get();
        ASSERT(state != nullptr);
        auto const& source = state->edge_textures[0];
        ASSERT(source != nullptr);
        engine::set_global_texture(OCCLUSION_TEXTURE_SLOT, source);
        return;
    }
    ASSERT(scene.view->white_texture != nullptr);
    engine::set_global_texture(OCCLUSION_TEXTURE_SLOT, scene.view->white_texture);
}

void bind_sky_textures(LitScene& scene) {
    auto* const sky = scene.park->owned_object.get();
    if (sky == nullptr) {
        return;
    }
    engine::set_global_texture(SKY_FIRST_TEXTURE_SLOT, sky->first_shared);
    engine::set_global_texture(SKY_SECOND_TEXTURE_SLOT, sky->second_shared);
    auto const underwater = static_cast<bool>((scene.view_state->render_flags >> UNDERWATER_RENDER_FLAG_SHIFT) & 1);
    sky->compute_sky_parameters(std::span(scene.parameters).subspan<11, 8>(), underwater, engine::mutable_camera_offset().y);
}

void draw_sun_lights(LitScene& scene) {
    auto& lights = engine::registered_lights();
    auto* first = lights.data();
    auto* last = lights.data() + lights.size();
    if (engine::RenderOptions::instance().separate_emission) {
        engine::set_global_texture(EMISSION_TEXTURE_SLOT, scene.view->emission_texture);
        last = first + 1;
    } else if (first == last) {
        return;
    }
    auto& objects = scene.main.renderer_objects;
    auto const variant = static_cast<std::size_t>(scene.variant);
    auto const caustics_index = scene.caustics != nullptr ? 1 : 0;
    for (auto const* it = first; it != last; ++it) {
        auto const& light = **it;
        if (!light.directional) {
            continue;
        }
        scene.parameters[4] = view_space_direction(light);
        scene.parameters[5] = {.x = light.color.x, .y = light.color.y, .z = light.color.z, .w = sun_visibility()};
        scene.parameters[7] = {.x = light.secondary_color.x, .y = light.secondary_color.y, .z = light.secondary_color.z, .w = 1.0f};
        if (!has_flag(scene.flags, LitPassFlag::sun_shadows)) {
            draw_full_screen(scene, objects.sun_ignore_shadows_shaders[variant].get());
            continue;
        }
        draw_full_screen(scene, objects.sun_without_shadows_shaders[variant].get());
        if (auto* const caustics = scene.caustics; caustics != nullptr) {
            scene.parameters[8] = {.x = caustics->frame_weight, .y = caustics->next_frame_weight, .z = 0.0f, .w = 0.0f};
            engine::set_global_texture(SHADOW_TEXTURE_SLOT, caustics->frame_textures[static_cast<std::size_t>(caustics->frame_index)]);
            engine::set_global_texture(COOKIE_TEXTURE_SLOT, caustics->frame_textures[static_cast<std::size_t>(caustics->next_frame_index)]);
        }
        engine::set_global_texture(ROTATION_DISC_TEXTURE_SLOT, scene.main.shadow_rotation_disc_texture);
        draw_full_screen(scene, objects.sun_with_shadows_shaders[variant][static_cast<std::size_t>(caustics_index)].get());
    }
}

void draw_cube_fog(LitScene& scene) {
    auto& slots = engine::RendererLightState::instance().global_textures;
    auto const variant = static_cast<std::size_t>(scene.variant);
    auto& objects = scene.main.renderer_objects;
    auto const& depth_texture = scene.view->linear_depth_texture;
    if (slots[CUBE_FOG_SOURCE_SLOT].get() == nullptr) {
        auto const flags = full_screen_draw_flags;
        auto* const draw = engine::begin_dynamic_draw(scene.context, objects.fog_shaders[variant].get(), &flags);
        scene.parameters[0] = engine::distance_fog_parameters();
        engine::set_global_texture(NORMAL_TEXTURE_SLOT, depth_texture);
        engine::gui::Size const size = scene.view->size;
        draw->draw_fullscreen_triangle(scene.view_state->viewport.size(), size, &scene.view_state->viewport);
        engine::end_dynamic_draw(draw);
        return;
    }
    engine::Plane<float> const plane = {.normal = {.x = 0.0f, .y = -1.0f, .z = 0.0f}, .offset = 750.0f};
    std::array<Vector4<float>, 3> state;
    engine::compute_ground_fog_state(&engine::active_fog_color(), &plane, engine::active_fog_density(), &state);
    auto const flags = full_screen_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(scene.context, objects.cube_fog_shaders[variant].get(), &flags);
    std::ranges::copy(scene.unprojection, scene.parameters.begin());
    scene.parameters[3] = state[0];
    scene.parameters[4] = state[2];
    auto request = engine::MatrixStateBit::inverse_model_view;
    engine::update_matrix_state(request);
    auto const& columns = engine::SceneMatrixState::instance().matrices.inverse_model_view.columns;
    scene.parameters[5] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
    scene.parameters[6] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
    scene.parameters[7] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
    engine::set_global_texture(NORMAL_TEXTURE_SLOT, depth_texture);
    engine::set_global_texture(ALBEDO_TEXTURE_SLOT, slots[CUBE_FOG_SOURCE_SLOT]);
    engine::gui::Size const size = scene.view->size;
    draw->draw_fullscreen_triangle(scene.view_state->viewport.size(), size, &scene.view_state->viewport);
    engine::end_dynamic_draw(draw);
}

void draw_ground_fog(LitScene& scene) {
    auto const flags = full_screen_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(scene.context, scene.main.renderer_objects.ground_fog_shaders[static_cast<std::size_t>(scene.variant)].get(), &flags);
    std::ranges::copy(scene.unprojection, scene.parameters.begin());
    std::array<Vector4<float>, 3> state;
    engine::compute_water_depth_state(&state);
    scene.parameters[3] = state[0];
    scene.parameters[4] = state[2];
    engine::set_global_texture(NORMAL_TEXTURE_SLOT, scene.view->linear_depth_texture);
    engine::gui::Size const size = scene.view->size;
    draw->draw_fullscreen_triangle(scene.view_state->viewport.size(), size, &scene.view_state->viewport);
    engine::end_dynamic_draw(draw);
}
}

void Main::render_lit_scene(RendererContext* context, Park* park, std::int32_t sample_variant, MainView* view, ViewState* view_state,
                              engine::LightRenderLists* lights, LitPassFlag const* pass_flags) {
    auto const flags = *pass_flags;
    LitScene scene = {.main = *this,
                      .context = context,
                      .park = park,
                      .variant = sample_variant,
                      .view = view,
                      .view_state = view_state,
                      .lights = lights,
                      .flags = flags,
                      .caustics = has_flag(flags, LitPassFlag::underwater) ? caustics_manager.get() : nullptr,
                      .parameters = engine::mutable_program_environment_parameters(),
                      .unprojection = {}};
    engine::gui::Size const view_size = view->size;
    auto const view_flags = view_state->flags;
    engine::Vector2<float> sample_offset = {};
    if (has_flag(flags, LitPassFlag::final_pass)) {
        sample_offset = view_state->sample_offset;
    }
    engine::compute_viewport_unprojection(engine::texture_origin_upper_left(), &view_state->viewport, &view_size,
                                        has_flag(view_flags, engine::ViewStateFlag::orthographic) ? &view_state->projection : nullptr, &view_state->tangents,
                                        &sample_offset.x, scene.unprojection);
    auto first_request = engine::MatrixStateBit::model_view;
    engine::update_matrix_state(first_request);
    std::ranges::copy(scene.unprojection, scene.parameters.begin());
    engine::set_global_texture(NORMAL_TEXTURE_SLOT, view->normal_texture);
    engine::set_global_texture(ALBEDO_TEXTURE_SLOT, view->albedo_texture);
    engine::set_global_texture(MATERIAL_TEXTURE_SLOT, view->material_texture);
    engine::set_global_texture(DEPTH_TEXTURE_SLOT, view->linear_depth_texture);
    if (!engine::registered_lights().empty()) {
        prepare_up_direction(scene);
        bind_occlusion_texture(scene);
        bind_sky_textures(scene);
        draw_sun_lights(scene);
    }
    scene.parameters[INVERSE_SIZE_PARAMETER_INDEX] = {.x = 1.0f / static_cast<float>(view->size.width), .y = 1.0f / static_cast<float>(view->size.height), .z = 0.0f, .w = 0.0f};
    auto& slots = engine::RendererLightState::instance().global_textures;
    ASSERT(slots[ATTENUATION_LOOKUP_SLOT].get() != nullptr);
    engine::set_global_texture(OCCLUSION_TEXTURE_SLOT, slots[ATTENUATION_LOOKUP_SLOT]);
    auto& lists = lights->lists;
    auto& volumes = *this->context;
    auto const variant = static_cast<std::size_t>(sample_variant);
    submit_point_lights(lists[2], volumes.point_light_outside_volumes[variant]);
    submit_point_lights(lists[1], volumes.point_light_inside_volumes[variant]);
    if (!lists[2].empty() || !lists[1].empty()) {
        engine::flush_render_queue(context);
    }
    draw_spot_lights(scene, lists[4], volumes.spot_light_outside_volumes[variant], SpotKind::plain);
    draw_spot_lights(scene, lists[3], volumes.spot_light_inside_volumes[variant], SpotKind::plain);
    draw_spot_lights(scene, lists[6], volumes.spot_light_cookie_outside_volumes[variant], SpotKind::cookie);
    draw_spot_lights(scene, lists[5], volumes.spot_light_cookie_inside_volumes[variant], SpotKind::cookie);
    draw_spot_lights(scene, lists[8], volumes.spot_light_shadow_outside_volumes[variant], SpotKind::shadow);
    draw_spot_lights(scene, lists[7], volumes.spot_light_shadow_inside_volumes[variant], SpotKind::shadow);
    draw_spot_lights(scene, lists[10], volumes.spot_light_shadow_cookie_outside_volumes[variant], SpotKind::shadow_cookie);
    draw_spot_lights(scene, lists[9], volumes.spot_light_shadow_cookie_inside_volumes[variant], SpotKind::shadow_cookie);
    if (engine::fog_active()) {
        draw_cube_fog(scene);
    }
    if (engine::engine_option(engine::EngineOption::water_cutout)) {
        draw_ground_fog(scene);
    }
    engine::release_global_textures(NORMAL_TEXTURE_SLOT, RELEASED_TEXTURE_COUNT);
}

void Main::prepare_loading_screen(engine::JobState* job, engine::FilePath const* image, bool* fills_screen) {
    engine::IntrusivePointer<engine::Bitmap> loaded;
    auto* const extended = new PreviewLoaderFactory::ExtendedParkData;
    extended->loading_panel_at_bottom = false;
    engine::IntrusivePointer<PreviewLoaderFactory::ExtendedParkData> extended_reference{extended};
    auto preview_loader = create_park_preview_loader(true, extended);
    engine::Bitmap* park_image = nullptr;
    {
        engine::gui::PreviewInformation information;
        auto const read = static_cast<engine::gui::PreviewLoader*>(preview_loader.get())->read_information(*job, *image, information);
        if (read && !information.used_fallback) {
            loaded = information.bitmap;
            park_image = loaded.get();
        }
    }
    *fills_screen = extended->loading_panel_at_bottom;
    auto* bitmap = park_image;
    if (bitmap == nullptr && !loading_image_missing) {
        loaded = MenuBackground::render({.width = 1920, .height = 1080});
        bitmap = loaded.get();
    }
    if (bitmap != nullptr) {
        build_loading_images(bitmap, park_image != nullptr);
    }
    if (loading_preview_textures == nullptr) {
        return;
    }
    job->set_progress_fade(1.0f);
    auto* const view = obtain_loading_view();
    view->set_listener(nullptr);
    view->show();
    obtain_loading_view()->set_listener(loading_preview_textures.get());
}

namespace {
constexpr std::uint32_t temporal_multisampling_render_flag = 0x4000;

constexpr std::int32_t VIEW_INPUT_TEXTURE_SLOT = 0x2f;

constexpr auto multisample_edge_draw_flags = engine::DynamicVertexFlag::position;

constexpr auto occluder_overlay_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color;

constexpr auto cursor_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::packed_color | engine::DynamicVertexFlag::first_texcoord_two;

constexpr float CURSOR_HALF_SIZE = 0.008f;

constexpr auto occluder_overlay_mode = engine::DebugDrawFlag::object_bounds | engine::DebugDrawFlag::light_bounds;
}

void Main::detect_multisample_edges(RendererContext* context, MainView* view, engine::gui::Rect const* viewport) {
    auto const msaa = view->msaa;
    if (msaa == 0) {
        return;
    }
    std::int32_t samples = msaa;
    engine::Renderer::instance()->get_integer(engine::RendererInteger::multisample_samples, &samples);
    std::size_t shader_index = 0;
    if (samples == 2) {
        shader_index = 0;
    } else if (samples == 8) {
        shader_index = 2;
    } else if (samples == 4) {
        shader_index = 1;
    } else {
        engine::throw_runtime_exception("Invalid msaa mode");
    }
    engine::RenderTargetClear const clear_buffers{};
    context->set_render_target(view->forward_frame_buffer.get(), viewport, &clear_buffers);
    auto const flags = multisample_edge_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, renderer_objects.msaa_edge_detection_shaders[shader_index].get(), &flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->linear_depth_texture);
    draw->draw_fullscreen_depth_triangle(viewport->size());
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
}

void Main::render_park_scene(RendererContext* context, Park* park, MainView* view, ViewState* view_state, engine::LightRenderLists* lights,
                               LitPassFlag const* pass_flags) {
    if (!multisampled(view)) {
        auto const flags = *pass_flags;
        render_lit_scene(context, park, 0, view, view_state, lights, &flags);
        return;
    }
    if ((view_state->render_flags & temporal_multisampling_render_flag) == 0) {
        auto const flags = *pass_flags;
        render_lit_scene(context, park, 1, view, view_state, lights, &flags);
        return;
    }
    detect_multisample_edges(context, view, &view_state->viewport);
    auto const first_flags = *pass_flags;
    render_lit_scene(context, park, 1, view, view_state, lights, &first_flags);
    auto const second_flags = *pass_flags;
    render_lit_scene(context, park, 2, view, view_state, lights, &second_flags);
}

void Main::render_occluder_overlay(RendererContext* context, ViewState* view_state) {
    auto const flags = occluder_overlay_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, renderer_objects.bounding_box_shader.get(), &flags);
    draw->begin_primitives(engine::DynamicPrimitiveType::lines);
    engine::scene_octree()->root->draw_bounds(view_state, view_state->active_plane_mask, &occluder_overlay_mode, draw);
    if (auto* const octree = engine::light_octree(); octree != nullptr) {
        octree->root->draw_bounds(view_state, view_state->active_plane_mask, &occluder_overlay_mode, draw);
    }
    engine::draw_occluder_bounds(draw);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
}

void Main::render_scene_overlays(RendererContext* context, ViewState* view_state, engine::StereoViewSetup const* setup) {
    auto* const play = Play::instance();
    auto const state = application_state();
    if (play != nullptr) {
        if (play->paused != 0 && state != ApplicationState::menu) {
            return;
        }
    } else if (state != ApplicationState::menu) {
        return;
    }
    auto& pointed = PointedObject::instance();
    if (pointed.object == nullptr || pointed.source != PointerSource::head_direction) {
        return;
    }
    auto const stereo = setup->stereo;
    auto const flags = cursor_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, renderer_objects.vr_dot_shader.get(), &flags);
    context->insert_marker("InteractionObject Cursor");
    engine::Matrix4x4<float> projection;
    engine::Renderer::current_projection_matrix(&projection);
    engine::Matrix4x3rm<float> view;
    auto view_is_similarity = false;
    engine::Renderer::current_view_matrix(&view, &view_is_similarity);
    std::array<engine::Vector3<float>, 4> corners;
    float alpha = 0.0f;
    if (stereo) {
        auto const* const object = static_cast<NLInteractionObject const*>(pointed.object.get());
        auto const offset_x = object->transformation.rows[0][3] - setup->head_position.x;
        auto const offset_y = object->transformation.rows[1][3] - setup->head_position.y;
        auto const offset_z = object->transformation.rows[2][3] - setup->head_position.z;
        auto const distance = std::sqrt(offset_x * offset_x + offset_y * offset_y + offset_z * offset_z);
        auto const margin = object->radius + 0.005f;
        auto const clamped = std::fmax(distance - margin, 0.0f);
        auto const fade = (clamped + -0.1f) * 2.5f;
        auto const faded_alpha = std::fmin(fade, 1.0f) * 0.7f;
        auto const depth = -clamped;
        corners = {{
            {.x = -CURSOR_HALF_SIZE, .y = -CURSOR_HALF_SIZE, .z = depth},
            {.x = CURSOR_HALF_SIZE, .y = -CURSOR_HALF_SIZE, .z = depth},
            {.x = CURSOR_HALF_SIZE, .y = CURSOR_HALF_SIZE, .z = depth},
            {.x = -CURSOR_HALF_SIZE, .y = CURSOR_HALF_SIZE, .z = depth},
        }};
        for (auto& corner : corners) {
            engine::Vector3<float> transformed;
            engine::transform_point_matrix4x3rm(setup->head_camera, corner, transformed);
            corner = transformed;
        }
        if (fade > 0.0f) {
            alpha = faded_alpha;
        }
    } else {
        auto const aspect_ratio_factor = view_state->aspect_ratio_factor;
        auto const width = view_state->viewport.width;
        auto const height = view_state->viewport.height;
        auto const width_float = static_cast<float>(width);
        auto const aspect = height == 0 ? 1.0f : width_float / static_cast<float>(height);
        auto const gui_width = engine::gui::screen_size()->width;
        auto const horizontal_pixels = 14.0f / static_cast<float>(gui_width);
        auto const horizontal = gui_width == 0 ? 0.01f : horizontal_pixels;
        auto const gui_scale = engine::gui::scale();
        auto const vertical_scale = aspect_ratio_factor * aspect;
        auto const negative_extent = -(horizontal * gui_scale);
        auto const lower = vertical_scale * negative_extent;
        auto const extent = horizontal * gui_scale;
        auto const upper = vertical_scale * extent;
        corners = {{
            {.x = negative_extent, .y = lower, .z = 0.0f},
            {.x = extent, .y = lower, .z = 0.0f},
            {.x = extent, .y = upper, .z = 0.0f},
            {.x = negative_extent, .y = upper, .z = 0.0f},
        }};
        auto const identity = engine::Matrix4x3rm<float>::identity();
        engine::Matrix4x4<float> orthographic;
        engine::set_orthographic_projection(orthographic, -1.0f, 1.0f, -1.0f, 1.0f, -1.0f, 1.0f);
        engine::Renderer::set_current_matrices(&orthographic, &identity, engine::CurrentMatricesFlag::model_view_is_similarity);
        alpha = 0.7f;
    }
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    auto const pointing_state = static_cast<NLInteractionObject const*>(pointed.object.get())->pointing_state;
    if (pointing_state == PointingState::pointed_disabled) {
        draw->float_color = {.x = 1.0f, .y = 0.0f, .z = 0.0f, .w = alpha};
    } else if (pointing_state == PointingState::pointed_enabled) {
        draw->float_color = {.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = alpha};
    } else {
        draw->float_color = {.x = 0.8f, .y = 0.8f, .z = 0.8f, .w = alpha};
    }
    draw->current_color_type = engine::VertexColorFormat::floating_point;
    std::array<engine::Vector2<float>, 4> const texcoords = {{{.x = 0.0f, .y = 0.0f}, {.x = 1.0f, .y = 0.0f}, {.x = 1.0f, .y = 1.0f}, {.x = 0.0f, .y = 1.0f}}};
    for (std::size_t index = 0; index < corners.size(); ++index) {
        draw->first_texcoord = {texcoords[index].x, texcoords[index].y, 0.0f, 1.0f};
        draw->vertex_at(&corners[index].x);
    }
    draw->end_primitives();
    engine::Renderer::set_current_matrices(&projection, &view, view_is_similarity ? engine::CurrentMatricesFlag::model_view_is_similarity : engine::CurrentMatricesFlag{});
    engine::end_dynamic_draw(draw);
}

namespace {
constexpr std::int32_t MAXIMUM_POSTER_MULTIPLE = 8;
}

void Main::start_poster_screenshot() {
    auto* const play = Play::instance();
    if (video_export != nullptr || application_state() != ApplicationState::play || play == nullptr || engine::head_mounted_display() != nullptr) {
        return;
    }
    if (screenshot_request != ScreenshotRequest::none) {
        return;
    }
    auto const render_size = main_view->render_size;
    if (render_size.width < 1 || render_size.height < 1) {
        return;
    }
    auto const previous_taking_screenshot = taking_screenshot;
    taking_screenshot = true;
    auto const previous_cursor_shown = play->cursor_shown;
    play->cursor_shown = true;
    play->apply_cursor_state();
    auto* const time_service = &engine::engine_time();
    auto const previous_poster_rendering = time_service->poster_rendering;
    time_service->poster_rendering = true;
    poster_screenshot = std::make_unique<PosterScreenshot>();
    auto const* const configuration = settings();
    auto const multiple_setting = configuration->poster_multiple;
    auto const multiple = multiple_setting > 1 ? std::min<std::int32_t>(multiple_setting, MAXIMUM_POSTER_MULTIPLE) : 1;
    auto const quality_setting = configuration->poster_quality;
    auto const pattern = quality_setting == PosterQuality::off ? PosterQuality::off : std::min(quality_setting, PosterQuality::low);
    poster_screenshot->initialize(&render_size, multiple, pattern, configuration->transparent_screenshots, false);
    auto const pass_total = poster_screenshot->pass_count();
    if (pass_total != 0) {
        screenshot_request = ScreenshotRequest::poster;
        engine::JobState job;
        engine::set_job_status(job, "Taking Poster Screenshot", engine::JobStatusStyle::cancellable);
        job.set_progress_text("Rendering image...");
        auto step = job.begin_progress_step(static_cast<std::uint64_t>(static_cast<std::int64_t>(pass_total)));
        auto rendered = false;
        while (true) {
            std::int32_t expected = 0;
            std::atomic_ref{engine::Renderer::pending_frames}.compare_exchange_strong(expected, 1, std::memory_order_relaxed);
            auto* poster = poster_screenshot.get();
            auto const cancelled = job.is_cancel_requested();
            if (poster == nullptr) {
                break;
            }
            if (cancelled) {
                poster->tile_size_mismatch = true;
            }
            if (poster->current_pass >= 0) {
                step.update(static_cast<std::uint64_t>(static_cast<std::uint32_t>(poster->current_pass)), nullptr);
                engine::pump_job_progress(&job, true);
                poster = poster_screenshot.get();
            }
            auto const mismatch = poster->tile_size_mismatch;
            auto const poster_finished = poster->finished;
            if (poster_finished) {
                rendered = true;
                break;
            }
            if (mismatch) {
                break;
            }
        }
        if (rendered) {
            poster_screenshot->release_capture_buffers();
            job.set_progress_text("Saving file...");
            engine::FilePath path;
            build_capture_path(0, "poster", true, &path);
            path.append(".png");
            auto* poster = poster_screenshot.get();
            auto saved = false;
            engine::IntrusivePointer<engine::BackgroundJob> saving;
            {
                std::function<void()> function = [&saved, &poster, &path] { saved = poster->save(&path); };
                saving = engine::make_function_background_job(function);
            }
            saving->enqueue(engine::BackgroundJobPriority::urgent);
            while (!std::atomic_ref<bool>{saving->finished}.load(std::memory_order_acquire)) {
                engine::pump_job_progress(&job, false);
            }
            if (saved) {
                auto const text = path.text;
                MainCommandQueue::instance()->post_message_format("Poster Screenshot saved to %s", text.c_str());
            }
        }
    }
    Play::instance()->cursor_shown = previous_cursor_shown;
    if (poster_screenshot != nullptr) {
        poster_screenshot->release_all_buffers();
        poster_screenshot.reset();
    }
    time_service->poster_rendering = previous_poster_rendering;
    screenshot_request = ScreenshotRequest::none;
    taking_screenshot = previous_taking_screenshot;
}

namespace {
constexpr std::uint32_t MULTISAMPLED_MINIMUM = 1;
}

bool Main::multisampled(MainView const* view) {
    return static_cast<std::uint32_t>(view->msaa) - MULTISAMPLED_MINIMUM <= 0xfd;
}

engine::Plane<float> Main::horizontal_plane(float offset) {
    return {.normal = {.x = 0.0f, .y = 1.0f, .z = 0.0f}, .offset = offset};
}

void Main::render_gui_layer(RendererContext* context, engine::StereoViewSetup const* setup, bool first_eye, bool overlay) const {
    engine::gui::GuiRenderParameters parameters;
    parameters.mirrors_head_mounted = false;
    if (first_eye) {
        if (auto* const queue = MainCommandQueue::instance(); queue != nullptr) {
            queue->synchronize();
        }
    }
    compute_gui_layout(&parameters.layout, &parameters.viewport);
    parameters.view_transform = setup->gui_transform;
    parameters.head_transform = setup->head_view;
    parameters.has_transforms = first_eye;
    parameters.mirrors_head_mounted = gui_layout_pending;
    engine::gui::render(context, &parameters, overlay);
}

namespace {
std::uint8_t graphics_device_logged = 0;

constexpr std::int32_t INITIALIZATION_SUCCEEDED = 0;

constexpr std::int32_t REQUIREMENTS_MISSING = 1;

constexpr std::int32_t INITIALIZATION_FAILED = 2;

constexpr std::uint32_t RANDOM_SEED_THREAD_STRIDE = 10000;

constexpr std::int64_t no_display_mode = -1;

constexpr std::uint32_t RESIZABLE_WINDOW = 0x2;

constexpr std::uint32_t accepts_dropped_files_window_flag = 0x40;

constexpr std::uint32_t centered_window_flag = 0x80;

constexpr std::uint32_t CLIENT_AREA_RECTANGLE = 0x200;

constexpr std::int32_t MINIMUM_WINDOW_EXTENT = 50;

constexpr std::int32_t HEAD_MOUNTED_WINDOW_INSET = 50;

constexpr std::int32_t HEAD_MOUNTED_WINDOW_SHRINK = 100;
}

struct WindowRequest {
    engine::gui::Rect rectangle;
    std::uint32_t flags = 0;
    WindowDisplayMode display_mode = WindowDisplayMode::window;
    std::int64_t display_mode_index = no_display_mode;
    bool keep_window_placement = false;

    void place();

private:
    static std::int32_t clamped_window_extent(std::int32_t saved, std::int32_t screen);
    static std::int32_t clamped_window_position(std::int32_t saved, std::int32_t extent, std::int32_t limit);
    static std::int32_t default_window_extent(std::int32_t screen);
};

namespace {
bool create_window(engine::Renderer* renderer, char const* title, WindowDisplayMode display_mode, std::uint32_t const* flags, std::int64_t display_mode_index,
                   engine::WindowState window_state, engine::gui::Rect const* rectangle, std::uint8_t multisample_quality) {
    return renderer->create_window(title, static_cast<engine::WindowMode>(display_mode), flags, display_mode_index,
                                   window_state != engine::WindowState::normal,
                                   rectangle, multisample_quality);
}

void replace_timedemo_statistics(Main& main, bool timedemo) {
    std::unique_ptr<TimedemoStatistics> statistics;
    if (timedemo) {
        statistics = std::make_unique<TimedemoStatistics>();
    }
    main.timedemo_statistics = std::move(statistics);
}

void open_console() {
    std::string title = application_name;
    title.append(" Native Console");
    engine::open_native_console(title.c_str(), !startup_parameters().no_native_console);
}

void log_startup_state() {
}

void initialize_threads() {
    auto const thread_count = engine::parallel_worker_count + 1;
    engine::log_at_level(engine::LogLevel::system)("Number of NL3D threads: %d\n", thread_count);
    auto const start = static_cast<std::uint32_t>(engine::System::milliseconds());
    engine::ParallelOptions{.thread_count = -1, .priority = engine::parallel_priority()}.parallel_for(0, thread_count, [start](std::int32_t begin, std::int32_t) {
        auto const deterministic = engine::engine_option(engine::EngineOption::timedemo);
        auto const seed = static_cast<std::uint32_t>(begin) * RANDOM_SEED_THREAD_STRIDE + start;
        engine::set_random_seed(deterministic ? 0 : seed);
    });
}

void detect_oculus_launcher(Main& main) {
    std::string parent;
    if (!engine::System::get_parent_process_path(parent) || parent.empty()) {
        return;
    }
    if (!engine::wildcard_match(parent.c_str(), "*\\ovrserver*.exe", true)) {
        return;
    }
    engine::leveled_log()(engine::LogLevel::notice, "%s\n", "Started through Oculus Library detected!");
    if (main.virtual_reality_mode == VirtualRealityMode::automatic) {
        main.virtual_reality_mode = VirtualRealityMode::forced;
    }
}

void load_settings() {
    {
        engine::JobState job;
        mutable_settings()->load(job);
    }
    mutable_settings()->remove_files_to_delete();
    backup_settings();
}

void start_telemetry() {
    if (!telemetry_server_enabled()) {
        auto* current = mutable_settings();
        if (!current->telemetry_server_enable) {
            return;
        }
        telemetry_server_enabled() = true;
        telemetry_server_port() = current->telemetry_server_port;
    }
    initialize_telemetry();
    if (start_telemetry_server(telemetry_server_port())) {
        engine::log_at_level(engine::LogLevel::notice)("Telemetry server started on port: %u\n", telemetry_server_port());
    }
}

void mount_data() {
    if (developer_mode_enabled()) {
        mount_development_data(mutable_settings()->development_data_path);
    }
    engine::FilePath data;
    data = engine::application_directory();
    data.append_component("data");
    mount_data_folder(data, true, true, false);
    for (auto const& directory : startup_parameters().data_directories) {
        mount_data_folder(directory, true, true, true);
        engine::FileSystemManager::instance().add_normal_file_system("base", directory, engine::FilePath("data"));
    }
    preload_default_coaster_style();
}

void log_graphics_device() {
    if (graphics_device_logged != 0) {
        return;
    }
    auto* renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    std::string device;
    renderer->get_name(engine::RendererName::device, &device);
    if (device.empty()) {
        return;
    }
    graphics_device_logged = 1;
    std::string renderer_name;
    renderer->get_name(engine::RendererName::full, &renderer_name);
    engine::log_at_level(engine::LogLevel::notice)("Renderer: %s\n", renderer_name.c_str());
    engine::log_at_level(engine::LogLevel::notice)("Graphics Device: %s\n", device.c_str());
}

char const* unsupported_virtual_reality_message(StartupParameters const& parameters) {
    if (parameters.oculus_vr) {
        static constexpr auto MESSAGE = joined_text("OculusVR is not supported on ", application_name, " for Mac");
        return MESSAGE.data();
    }
    if (parameters.open_vr) {
        return nullptr;
    }
    if (parameters.open_xr) {
        static constexpr auto MESSAGE = joined_text("OpenXR is not supported on ", application_name, " for Mac");
        return MESSAGE.data();
    }
    return nullptr;
}

DeviceSelectionOption virtual_reality_options(StartupParameters const& parameters) {
    if (!parameters.oculus_vr && parameters.open_vr) {
        return DeviceSelectionOption::open_vr | DeviceSelectionOption::oculus_disabled | DeviceSelectionOption::open_xr_disabled;
    }
    return DeviceSelectionOption::oculus_disabled | DeviceSelectionOption::open_xr_disabled;
}
}

bool Main::start_renderer() {
    auto const& parameters = startup_parameters();
    if (parameters.stereo_3d) {
        engine::log_at_level(engine::LogLevel::notice)("Stereo 3D mode activated\n");
        stereo_mode() = true;
    }
    if (auto const* message = unsupported_virtual_reality_message(parameters); message != nullptr) {
        engine::leveled_log()(engine::LogLevel::warning, "%s\n", message);
    }
    auto options = static_cast<std::uint16_t>(virtual_reality_options(parameters));
    detect_virtual_reality(&options, engine::Renderer::instance());
    auto* display = engine::head_mounted_display();
    head_mounted_display_present = display != nullptr;
    auto const multi_gpu = parameters.multi_gpu;
    engine::RendererFeatures const features{.bits = multi_gpu == MultiGpuOption::multi_gpu ? 2u : (multi_gpu == MultiGpuOption::no_detection ? 4u : 0u)};
    if (!engine::Renderer::instance()->init(&features, display)) {
        std::string name;
        engine::Renderer::instance()->get_name(engine::RendererName::short_name, &name);
        engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: cannot initialize renderer \"%s\"\n", name.c_str());
        return false;
    }
    log_graphics_device();
    engine::set_renderer_listener(this);
    collect_display_modes();
    return true;
}

std::int32_t WindowRequest::clamped_window_extent(std::int32_t saved, std::int32_t screen) {
    if (static_cast<std::uint32_t>(saved) > static_cast<std::uint32_t>(MINIMUM_WINDOW_EXTENT)) {
        return saved < screen ? saved : screen;
    }
    return MINIMUM_WINDOW_EXTENT;
}

std::int32_t WindowRequest::clamped_window_position(std::int32_t saved, std::int32_t extent, std::int32_t limit) {
    auto const minimum = 20 - extent;
    if (saved > minimum) {
        return saved < limit ? saved : limit;
    }
    return minimum;
}

std::int32_t WindowRequest::default_window_extent(std::int32_t screen) {
    auto const scaled = static_cast<std::int32_t>(static_cast<std::int64_t>(static_cast<double>(screen) * 0.8));
    if (scaled > MINIMUM_WINDOW_EXTENT) {
        return scaled < screen ? scaled : screen;
    }
    return MINIMUM_WINDOW_EXTENT;
}

void WindowRequest::place() {
    auto const mode = engine::Renderer::instance()->get_current_display_mode();
    auto const* current = mutable_settings();
    auto const screen_width = static_cast<std::int32_t>(mode.width);
    auto const screen_height = static_cast<std::int32_t>(mode.height);
    if (current->window_width >= 1 && current->window_height >= 1) {
        auto const width = clamped_window_extent(current->window_width, screen_width);
        auto const height = clamped_window_extent(current->window_height, screen_height);
        rectangle = {.x = clamped_window_position(current->window_x, width, screen_width + -20),
                             .y = clamped_window_position(current->window_y, height, screen_height + -40),
                             .width = width,
                             .height = height};
        auto const placement = current->window_state == engine::WindowState::normal ? 0x100u | accepts_dropped_files_window_flag | RESIZABLE_WINDOW : accepts_dropped_files_window_flag | RESIZABLE_WINDOW;
        flags = placement | flags;
    } else {
        rectangle = {.x = 0, .y = 0, .width = default_window_extent(screen_width), .height = default_window_extent(screen_height)};
        flags = flags | CLIENT_AREA_RECTANGLE | centered_window_flag | accepts_dropped_files_window_flag | RESIZABLE_WINDOW;
    }
    keep_window_placement = false;
    display_mode = WindowDisplayMode::window;
    display_mode_index = no_display_mode;
}

WindowRequest Main::window_request() {
    WindowRequest request;
    if (engine::head_mounted_display() != nullptr) {
        auto const mode = engine::Renderer::instance()->get_current_display_mode();
        request.keep_window_placement = false;
        request.display_mode = WindowDisplayMode::window;
        request.rectangle = {.x = HEAD_MOUNTED_WINDOW_INSET,
                             .y = HEAD_MOUNTED_WINDOW_INSET,
                             .width = static_cast<std::int32_t>(mode.width) - HEAD_MOUNTED_WINDOW_SHRINK,
                             .height = static_cast<std::int32_t>(mode.height) - HEAD_MOUNTED_WINDOW_SHRINK};
        mutable_settings()->window_state = engine::WindowState::normal;
        request.display_mode_index = no_display_mode;
        request.flags = CLIENT_AREA_RECTANGLE | RESIZABLE_WINDOW;
        return request;
    }
    auto* current = mutable_settings();
    request.flags = current->vertical_sync;
    auto const display_mode = current->display_mode;
    engine::gui::Size const resolution{.width = current->width, .height = current->height};
    if (display_mode == WindowDisplayMode::borderless_fullscreen) {
        auto const index = engine::find_nearest_size(window_sizes, resolution);
        if (index != -1) {
            auto const width = window_sizes[static_cast<std::size_t>(index)].width;
            request.rectangle = {.x = 0, .y = 0, .width = width, .height = width};
            request.keep_window_placement = true;
            request.display_mode_index = no_display_mode;
            request.display_mode = WindowDisplayMode::borderless_fullscreen;
            return request;
        }
        mutable_settings()->display_mode = WindowDisplayMode::window;
        request.place();
        return request;
    }
    if (display_mode == WindowDisplayMode::exclusive_fullscreen) {
        auto const index =
            engine::Renderer::instance()->find_display_mode(&display_mode_indices, &resolution, current->bits_per_pixel, current->refresh_rate);
        if (index != -1) {
            request.display_mode_index = static_cast<std::int64_t>(display_mode_indices[static_cast<std::size_t>(index)]);
            request.flags = request.flags | CLIENT_AREA_RECTANGLE;
            request.rectangle = {};
            request.display_mode = WindowDisplayMode::exclusive_fullscreen;
            request.keep_window_placement = true;
            return request;
        }
        mutable_settings()->display_mode = WindowDisplayMode::window;
        request.place();
        return request;
    }
    request.place();
    return request;
}

namespace {
void show_vidrestart_check_dialog() {
    engine::IntrusivePointer<VidrestartCheckMessageDialog> const dialog{new VidrestartCheckMessageDialog()};
    dialog->show();
}

void post_open_park_message(StartupParameters const& parameters) {
    engine::IntrusivePointer<TelemetryWindowMessage> const message{new TelemetryWindowMessage(TelemetryCommand::open_park)};
    auto const* text = parameters.open_park_path.c_str();
    if (engine::FilePath::validate_text(text, true, true) || engine::FilePath::is_valid_text(text)) {
        message->path.set_native_text(engine::utf8_path(text));
    }
    auto& path = message->path;
    if (!path.text.empty()) {
        if (path.text.front() != '/' && path.protocol_separator() == -1) {
            engine::FilePath absolute;
            engine::System::get_current_directory(absolute);
            absolute.append_path(path);
            path.swap(absolute);
        }
        message->boolean_argument = parameters.open_paused;
        engine::Renderer::instance()->post_message(message.get());
    }
}

void open_park_from_command_line() {
    auto& parameters = startup_parameters();
    post_open_park_message(parameters);
    parameters.open_park_path.clear();
    parameters.open_park = false;
    parameters.open_file_from_finder = false;
    parameters.open_paused = false;
}
}

struct LoopResult {
    std::int32_t result = INITIALIZATION_SUCCEEDED;
    bool store_settings = false;
    bool keep_window_placement = false;
    bool first_window_failed = false;
};

LoopResult Main::run_windows() {
    auto restart_with_revert = false;
    auto first_window = true;
    while (true) {
        auto const request = window_request();
        auto const created = create_window(engine::Renderer::instance(), application_name, request.display_mode, &request.flags, request.display_mode_index,
                                           mutable_settings()->window_state, &request.rectangle, 0);
        if (!created) {
            return {.result = INITIALIZATION_FAILED,
                    .store_settings = false,
                    .keep_window_placement = request.keep_window_placement,
                    .first_window_failed = first_window};
        }
        log_graphics_device();
        log_renderer_capabilities();
        if (renderer_requirements_missing()) {
            return {.result = REQUIREMENTS_MISSING,
                    .store_settings = false,
                    .keep_window_placement = request.keep_window_placement,
                    .first_window_failed = first_window};
        }
        first_window = false;
        initialize_occlusion_buffers();
        apply_settings();
        create_renderer_objects();
        main_loop_ready = true;
        application_state() = ApplicationState::dialog;
        redraw_requested = true;
        show_main_menu();
        if (restart_with_revert) {
            show_vidrestart_check_dialog();
        } else if (startup_parameters().open_park) {
            open_park_from_command_line();
        }
        engine::set_parallel_priority(engine::head_mounted_display() == nullptr ? engine::ThreadPriority::highest : engine::ThreadPriority::normal);
        engine::leveled_log()(engine::LogLevel::detail, "%s", "Entering main loop...\n");
        auto const exit_code = engine::Renderer::instance()->run();
        engine::log_at_level(engine::LogLevel::detail)("Exiting from main loop: %d\n", exit_code);
        if (exit_code == 1) {
            restart_with_revert = true;
            engine::log_at_level(engine::LogLevel::notice)("Renderer restart requested\n");
        } else if (exit_code == 2) {
            restart_with_revert = false;
            engine::log_at_level(engine::LogLevel::notice)("Renderer restart (no revert) requested\n");
        } else {
            return {.result = INITIALIZATION_SUCCEEDED, .store_settings = true, .keep_window_placement = request.keep_window_placement};
        }
        close_window(true, request.keep_window_placement);
    }
}

namespace {
void stop_renderer() {
    auto* renderer = engine::Renderer::instance();
    if (renderer == nullptr) {
        return;
    }
    engine::log_at_level(engine::LogLevel::notice)("Shutting down renderer...\n");
    engine::set_renderer_listener(nullptr);
    renderer->deinit();
}

void report_failure(std::int32_t result) {
    if (result == INITIALIZATION_FAILED) {
        engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::critical, application_name,
                                       "Initialization failed\n\nCheck the message console for details.\n\nPressing OK will abort.");
        return;
    }
    if (result == REQUIREMENTS_MISSING) {
        engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::critical, application_name,
                                       "This application requires some features not available on this computer.\n\nCheck the message console for "
                                       "details.\n\nPressing OK will abort.");
    }
}

void stop_telemetry() {
    if (!telemetry_server_enabled()) {
        return;
    }
    stop_telemetry_server();
    shutdown_telemetry();
    telemetry_server_enabled() = false;
}

void run_update_installer() {
    if (update_installer_path().text.empty()) {
        return;
    }
    std::vector<std::string> arguments;
    if (update_installer_silent()) {
        arguments.emplace_back("/S");
    }
    if (update_installer_target_directory()) {
        std::string argument = "/D=";
        {
            std::string directory;
            engine::application_directory().get_text(directory);
            argument.append(directory.data(), directory.size());
        }
        arguments.push_back(argument);
    }
    engine::System::shell_execute(update_installer_path(), arguments);
    update_installer_path().clear();
}

void close_log_file() {
    if (log_file_front_end == nullptr) {
        return;
    }
    engine::remove_console_front_end(log_file_front_end.get());
    log_file_front_end.reset();
}

void finish_application(std::int32_t result) {
    stop_renderer();
    report_failure(result);
    stop_telemetry();
    if (result != INITIALIZATION_SUCCEEDED) {
        terminate_after_failed_start();
    }
    engine::log_at_level(engine::LogLevel::notice)("Shutting down application...\n");
    {
        engine::JobState job;
        mutable_settings()->save(job);
    }
    run_update_installer();
    PointedObject::instance().object.reset();
    PointedObject::instance().source = PointerSource::none;
    FrameAverager::instance_owner().reset();
    if (auto* const library = multi_browser_library_instance.get(); library != nullptr) {
        engine::JobState job;
        if (library->loaded) {
            library->save(job);
        }
        multi_browser_library_instance.reset();
    }
    unit_system().reset();
    used_packs().clear();
    for (auto& reference : editor_handle_mesh_slots) {
        reference.reset();
    }
    editor_gizmo_library.reset();
    editor_selection_pick_entity_slot().reset();
    HelpBrowser::instance_owner().reset();
    cache_file_manager.reset();
    settings_backup_owner().reset();
    settings_owner().reset();
    SaveGameStorage::instance_owner().reset();
    if (engine::head_mounted_display() != nullptr) {
        deinitialize_virtual_reality_device();
    }
    engine::leveled_log()(engine::LogLevel::detail, "%s", "End of log\n");
    close_log_file();
    engine::deinitialize_engine();
}
}

void Main::prepare_application() {
    auto& parameters = startup_parameters();
    auto const timedemo = parameters.timedemo;
    timedemo_mode() = timedemo;
    if (developer_mode_enabled()) {
        if (parameters.opengl_check_texture_error) {
            engine::RendererStaticFlags::instance().opengl_texture_error_checking = true;
        }
    }
    replace_timedemo_statistics(*this, timedemo);
    renderer_type = parameters.renderer_type;
    virtual_reality_mode = parameters.vr_mode;
    engine::set_c_locale();
    engine::set_engine_option(engine::EngineOption::timedemo, timedemo_mode());
    engine::set_engine_option(engine::EngineOption::no_direct_write,parameters.no_direct_write);
    initialize_application();
    if (parameters.stereo_3d) {
        virtual_reality_mode = VirtualRealityMode::disabled;
    }
    engine::RendererStaticFlags::instance().opengl_debug_output = parameters.opengl_debug_output;
    open_log_file();
    open_console();
    log_welcome();
    log_startup_state();
    initialize_threads();
    detect_oculus_launcher(*this);
    create_cache_file_manager();
    run_self_tests();
    load_settings();
    start_telemetry();
    mount_data();
    check_data_version();
}

std::int32_t Main::run_renderer() {
    if (renderer_type == engine::RendererBackend::automatic) {
        renderer_type = settings()->graphics_api;
    }
    std::vector<engine::RendererBackend> failed;
    auto result = INITIALIZATION_FAILED;
    while (engine::RendererFactory::create(renderer_type, failed)) {
        if (start_renderer()) {
            auto const outcome = run_windows();
            if (!outcome.first_window_failed) {
                engine::log_at_level(engine::LogLevel::notice)("Quitting application...\n");
                close_window(outcome.store_settings, outcome.keep_window_placement);
                return outcome.result;
            }
            result = outcome.result;
            close_window(false, outcome.keep_window_placement);
            stop_renderer();
        }
        failed.push_back(engine::RendererFactory::active());
        engine::Renderer::owned_instance().reset();
    }
    engine::log_at_level(engine::LogLevel::error)("FATAL ERROR: cannot bind any renderer");
    report_missing_graphics_driver();
    return result;
}

void Main::run() {
    prepare_application();
    finish_application(run_renderer());
    if (restart_arguments.has_value() && !engine::System::start_new_instance(*restart_arguments)) {
        auto const message = "The application could not be restarted. Please start it again.\n\n" + engine::System::take_last_error();
        engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::warning, application_name, message.c_str());
    }
}

namespace {
constexpr std::uint32_t TRANSPARENT_OBJECT_MASK = 0xfffb37fe;

constexpr std::uint32_t transparent_render_flags = 0xffff3b57;

constexpr std::uint32_t opaque_render_flags = 0xffff7fff;

constexpr std::int32_t CUBE_MAP_FACE_COUNT = 6;

constexpr std::uint16_t cube_map_view_flags = 2;

constexpr std::uint32_t cube_map_render_flags_mask = 0xffff7a3f;

constexpr std::array<char const*, 6> CUBE_MAP_FACE_SUFFIXES = {"-east", "-west", "-up", "-down", "-north", "-south"};

struct ScreenshotSaveJob {
    engine::IntrusivePointer<engine::Bitmap> bitmap;
    engine::FilePath path;
    std::uint8_t transparent = 0;

    void operator()() const {
        auto saver = engine::create_png_bitmap_loader_and_saver(false);
        saver->save_to_file(bitmap.get(), path, false, transparent != 0, UINT8_MAX);
    }
};

struct CubeMapFaceSaver {
    engine::FilePath const* path = nullptr;
    engine::CubeMap const* cube_map = nullptr;
    std::int32_t size = 0;

    void operator()(std::int32_t index) const {
        engine::FilePath file_path(*path);
        file_path.append(CUBE_MAP_FACE_SUFFIXES[static_cast<std::size_t>(index)]);
        auto saver = engine::create_png_bitmap_loader_and_saver(false);
        file_path.append(saver->extension());
        std::string text;
        file_path.get_text(text);
        engine::log_notice("Saving: %s\n", text.c_str());
        engine::IntrusivePointer<engine::Bitmap> bitmap = engine::create_bitmap();
        bitmap->set_size({.width = size, .height = size});
        auto const face_size = cube_map->face_size;
        ASSERT(face_size == static_cast<std::uint64_t>(size) * static_cast<std::uint64_t>(size) * 4);
        auto* const destination = bitmap->pixels.get();
        std::memcpy(destination, cube_map->face(index, 0), face_size);
        bitmap->flip_vertical();
        std::uint32_t level = 0xff;
        if (size == 0x400) {
            level = 0xdc;
        } else if (size == 0x800) {
            level = 0xc8;
        } else if (size > 0x800) {
            level = 0x80;
        }
        saver->save_to_file(bitmap.get(), file_path, false, false, static_cast<std::uint8_t>(level));
    }
};
}

void Main::take_screenshot(engine::RendererContext* context, engine::gui::Size const* size, engine::gui::Size const* render_size) {
    auto const width = render_size->width;
    auto const height = render_size->height;
    engine::ViewportRectangle const viewport = {.x = 0, .y = 0, .width = width, .height = height};
    engine::log_notice("Taking screenshot...\n");
    auto* const time_service = &engine::engine_time();
    auto* const renderer = context->renderer;
    auto const transparent = settings()->transparent_screenshots;
    auto multisampling_disabled = false;
    if (transparent) {
        if (context->get_boolean(engine::RendererContextBoolean::multisampling)) {
            multisampling_disabled = true;
            context->set_boolean(engine::RendererContextBoolean::multisampling, false);
        }
    }
    if (width >= 1 && height >= 1) {
        auto capture = renderer->create_pixel_buffer_object();
        engine::RenderFrameParameters parameters;
        parameters.viewport = {.x = 0, .y = 0, .width = size->width, .height = size->height};
        auto single_pass = true;
        if (transparent) {
            parameters.frame_flags |= engine::RenderFrameFlag::own_clear_color;
            parameters.clear_color = 0;
            parameters.object_mask &= TRANSPARENT_OBJECT_MASK;
            parameters.render_flags &= transparent_render_flags;
        } else if (settings()->fsaa != AntialiasingMode::smaa_temporal_2x) {
            parameters.render_flags &= opaque_render_flags;
        } else {
            single_pass = false;
        }
        apply_temporal_sample_offset(&parameters);
        render_scene(context, &parameters, false, settings()->high_lod_screenshots, RenderTarget::screenshot);
        if (!single_pass) {
            apply_temporal_sample_offset(&parameters);
            render_scene(context, &parameters, false, settings()->high_lod_screenshots, RenderTarget::screenshot);
        }
        auto const swapped_channels = renderer->get_boolean(engine::RendererBoolean::bgra_read_preferred);
        engine::IntrusivePointer<engine::Bitmap> bitmap = engine::create_bitmap();
        engine::BitmapSize const bitmap_size = {.width = width, .height = height};
        bitmap->set_size(bitmap_size);
        auto* const pixels = bitmap->pixels.get();
        auto const format = swapped_channels ? engine::PixelFormat::bgra8 : engine::PixelFormat::rgba8;
        main_view->read_pixels(context, viewport, format, capture.get(), pixels);
        auto const pixel_count = static_cast<std::int64_t>(static_cast<std::int32_t>(static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width)));
        auto const iterations = static_cast<std::uint64_t>(pixel_count) > 1 ? static_cast<std::uint64_t>(pixel_count) : 1;
        if (transparent) {
            parameters.clear_color = 0xffffffff;
            render_scene(context, &parameters, false, settings()->high_lod_screenshots, RenderTarget::transparent_screenshot);
            auto const second_pixels =
                std::make_unique_for_overwrite<std::uint32_t[]>(pixel_count >= 0 ? static_cast<std::size_t>(pixel_count) : ~std::size_t{0});
            main_view->read_pixels(context, viewport, format, capture.get(), second_pixels.get());
            capture.reset();
            for (std::uint64_t index = 0; index < iterations; ++index) {
                recover_screenshot_pixel(pixels[index], second_pixels[index], swapped_channels);
            }
        } else {
            capture.reset();
            for (std::uint64_t index = 0; index < iterations; ++index) {
                engine::PackedColor color{.channels = pixels[index]};
                color.set_channel(3, static_cast<std::uint8_t>(0xff));
                pixels[index] = color.channels;
            }
        }
        if (swapped_channels) {
            for (std::uint64_t index = 0; index < iterations; ++index) {
                pixels[index] = swapped_red_and_blue(pixels[index]);
            }
        }
        engine::FilePath path;
        build_capture_path(0, "screenshot", true, &path);
        path.append(".png");
        engine::IntrusivePointer<engine::BackgroundJob> job;
        {
            ScreenshotSaveJob captured{.bitmap = bitmap, .path = path, .transparent = transparent};
            std::function<void()> function(std::move(captured));
            job = engine::make_function_background_job(function);
        }
        job->enqueue(engine::BackgroundJobPriority::relaxed);
        std::string text;
        path.get_text(text);
        MainCommandQueue::instance()->post_message_format("Saving Screenshot to: %s", text.c_str());
        engine::System::sleep(200);
    }
    if (multisampling_disabled) {
        context->set_boolean(engine::RendererContextBoolean::multisampling, true);
    }
    if (head_mounted_mode()) {
        auto const buffers = engine::ClearBuffer::color;
        context->clear(&buffers, 0xff000000, 0);
    }
    time_service->reset_samples();
}

void Main::take_cube_map_screenshot(engine::RendererContext* context, void const*, void const*, bool interactive) {
    std::int32_t maximum_size = 0x800;
    context->renderer->get_integer(engine::RendererInteger::maximum_texture_size, &maximum_size);
    auto const* const configuration = settings();
    auto const configured_size = static_cast<std::int32_t>(configuration->cube_screenshot_maximum_size);
    auto size = maximum_size < configured_size ? maximum_size : configured_size;
    auto finish = [&] {
        if (head_mounted_mode()) {
            auto const buffers = engine::ClearBuffer::color;
            context->clear(&buffers, 0xff000000, 0);
        }
    };
    if (size == 0) {
        finish();
        return;
    }
    {
        std::uint32_t candidate = 1;
        std::uint32_t previous = 1;
        auto const limit = static_cast<std::uint32_t>(size);
        for (;;) {
            if (candidate == limit) {
                break;
            }
            previous = candidate;
            candidate <<= 1;
            if (candidate <= limit) {
                continue;
            }
            size = static_cast<std::int32_t>(previous & 0x7fffffff);
            break;
        }
    }
    std::int32_t render_size = 0;
    if (size >= 0x400) {
        auto const doubled = static_cast<std::int32_t>(static_cast<std::uint32_t>(size) << (static_cast<std::uint32_t>(size) < 0x1000 ? 1 : 0));
        render_size = maximum_size < doubled ? maximum_size : doubled;
    } else {
        auto const quadrupled = static_cast<std::int32_t>(static_cast<std::uint32_t>(size) << 2);
        auto const wanted = quadrupled > 0x400 ? quadrupled : 0x400;
        render_size = maximum_size < wanted ? maximum_size : wanted;
        if (size < 1) {
            finish();
            return;
        }
    }
    auto const remaining_size = static_cast<std::uint32_t>(size) - 1;
    auto filter_passes = remaining_size < configuration->cube_screenshot_filter_passes ? remaining_size : static_cast<std::uint32_t>(configuration->cube_screenshot_filter_passes);
    auto const capture_cube_map = [&]() -> bool {
        engine::JobState job;
        engine::RenderFrameParameters parameters;
        parameters.render_flags &= cube_map_render_flags_mask;
        engine::FilePath path;
        build_capture_path(0, "cubemap", true, &path);
        parameters.frame_flags |= engine::RenderFrameFlag::without_gui;
        parameters.viewport = {.x = 0, .y = 0, .width = render_size, .height = render_size};
        engine::ViewportRectangle const viewport = {.x = 0, .y = 0, .width = render_size, .height = render_size};
        auto capture = engine::Renderer::instance()->create_pixel_buffer_object();
        std::uint16_t const view_flags = cube_map_view_flags;
        engine::gui::Size const view_size = {.width = render_size, .height = render_size};
        alternate_view = engine::create_g_buffer(job, view_size, view_size, 0, &view_flags);
        auto* const created_view = alternate_view.get();
        if (created_view == nullptr) {
            capture.reset();
            return false;
        }
        auto* view = created_view;
        if (view->ambient_occlusion != nullptr && view->ambient_occlusion->state != nullptr) {
            view->ambient_occlusion->state->complete_requested_mode();
            view = alternate_view.get();
        }
        engine::CubeMap cube_map;
        cube_map.allocate(size, engine::PixelFormat::rgba8);
        auto const expected_face_size = static_cast<std::uint64_t>(size) * static_cast<std::uint64_t>(size) * 4;
        for (std::int32_t face = 0; face < CUBE_MAP_FACE_COUNT; ++face) {
            auto bitmap = engine::create_bitmap();
            bitmap->set_size({.width = render_size, .height = render_size});
            parameters.cube_face = engine::FIRST_CUBE_FACES[static_cast<std::size_t>(face)];
            if (face == 0 && interactive) {
                parameters.frame_flags |= engine::RenderFrameFlag::own_clear_color;
                parameters.clear_color = 0xff000000;
            } else {
                parameters.frame_flags &= ~engine::RenderFrameFlag::own_clear_color;
            }
            render_scene(context, &parameters, false, true, RenderTarget::cube_map_screenshot);
            auto* const pixels = bitmap->pixels.get();
            auto* const frame_buffer = view->postfx_frame_buffers[view->postfx_current_index].get();
            if (capture.get()->start_read(context, frame_buffer, 0, &viewport, engine::PixelFormat::rgba8, false)) {
                capture.get()->finish_read(context, true, pixels);
            }
            if (render_size != size) {
                bitmap->resize({.width = size, .height = size}, true, true);
            }
            ASSERT(cube_map.face_size == expected_face_size);
            auto* const source = bitmap->pixels.get();
            std::memcpy(cube_map.face(face, 0), source, expected_face_size);
        }
        alternate_view.reset();
        capture.reset();
        engine::ParallelOptions const options = {.thread_count = engine::AUTOMATIC_THREAD_COUNT, .priority = engine::parallel_priority()};
        if (filter_passes != 0) {
            cube_map.convert_to_float_rgb();
            do {
                cube_map.low_pass_filter_cube_image_parallel_threaded();
            } while (--filter_passes != 0);
            cube_map.convert_to_rgba8();
        }
        engine::log_notice("Taking Cube-Map screenshot...\n");
        {
            std::function<void(std::int32_t)> const function = CubeMapFaceSaver{.path = &path, .cube_map = &cube_map, .size = size};
            options.parallel_for_each(0, CUBE_MAP_FACE_COUNT, function);
        }
        std::string text;
        path.get_text(text);
        MainCommandQueue::instance()->post_message_format("Cube-Map screenshot saved to: %s", text.c_str());
        return true;
    };
    if (capture_cube_map()) {
        finish();
    }
}

void Main::render_poster_tile(engine::RendererContext* context, PosterScreenshot* poster) {
    engine::RenderFrameParameters parameters;
    auto* const renderer = context->renderer;
    auto multisampling_disabled = false;
    if (poster->alpha_recovery_passes != 0 && context->get_boolean(engine::RendererContextBoolean::multisampling)) {
        multisampling_disabled = true;
        context->set_boolean(engine::RendererContextBoolean::multisampling, false);
    }
    auto const multiple = poster->multiple;
    auto const lod_bias_supported = renderer->get_boolean(engine::RendererBoolean::texture_lod_bias);
    if (lod_bias_supported && context->renderer->get_boolean(engine::RendererBoolean::texture_lod_bias)) {
        context->set_texture_lod_bias(std::log(static_cast<float>(multiple)) / -0.6931472f);
    }
    auto const pass_index = poster->next_pass_index();
    if (pass_index != -1) {
        auto const pass = poster->get_pass(pass_index, &parameters);
        render_scene(context, &parameters, false, true, RenderTarget::poster_tile);
        poster->capture_pass(context, &pass, main_view->postfx_frame_buffers[main_view->postfx_current_index].get());
    }
    if (lod_bias_supported) {
        context->set_texture_lod_bias(0.0f);
    }
    if (multisampling_disabled) {
        context->set_boolean(engine::RendererContextBoolean::multisampling, true);
    }
}

namespace {
std::uint8_t clamped(std::uint8_t value, std::int32_t maximum) {
    if (value == 0) {
        return 0;
    }
    return static_cast<std::uint8_t>(std::min<std::int32_t>(value, maximum));
}

void inform(char const* text) {
    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
    engine::gui::MessageDialog::show_modal("Setup", text, &buttons);
}
}

void Main::show_setup() {
    if (engine::gui::GuiState::instance()->has_dialog_window()) {
        return;
    }
    auto* const display = engine::head_mounted_display();
    engine::IntrusivePointer<SetupDialog> dialog{new SetupDialog(&display_mode_indices, &window_sizes)};
    auto* const global = settings_instance();
    global->texture_filter = clamped(global->texture_filter, maximum_texture_filter());
    global->shadow_quality = clamped(global->shadow_quality, MAXIMUM_SHADOW_QUALITY);
    auto& chosen = dialog->settings;
    chosen.assign(*global);
    if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
        return;
    }
    if (borderless_instead_of_windowed() && chosen.display_mode == WindowDisplayMode::exclusive_fullscreen) {
        chosen.display_mode = WindowDisplayMode::borderless_fullscreen;
    }
    auto const windowed = display == nullptr && chosen.display_mode == WindowDisplayMode::borderless_fullscreen;
    auto const fullscreen = display == nullptr && chosen.display_mode == WindowDisplayMode::exclusive_fullscreen;
    bool restart;
    if ((windowed || fullscreen) && (chosen.width != global->width || chosen.height != global->height)) {
        restart = true;
    } else if (fullscreen && (chosen.bits_per_pixel != global->bits_per_pixel || chosen.refresh_rate != global->refresh_rate)) {
        restart = true;
    } else {
        restart = chosen.display_mode != global->display_mode;
    }
    auto const development_data_changed = developer_mode() && chosen.development_data_path.text != global->development_data_path.text;
    auto const graphics_api_changed = chosen.graphics_api != global->graphics_api;
    auto const virtual_reality = display != nullptr;
    auto const chosen_ssao = virtual_reality ? chosen.ssao_vr : chosen.ssao;
    auto const previous_ssao = virtual_reality ? global->ssao_vr : global->ssao;
    auto const graphics_changed =
        chosen.fsaa != global->fsaa || chosen_ssao != previous_ssao || chosen.shadow_quality != global->shadow_quality;
    auto const chosen_background_quality = chosen.background_quality;
    auto const previous_background_quality = global->background_quality;
    auto const chosen_texture_resolution = chosen.texture_resolution;
    auto const previous_texture_resolution = global->texture_resolution;
    auto const chosen_light_shaft_quality = chosen.light_shaft_quality;
    auto const previous_light_shaft_quality = global->light_shaft_quality;
    auto const sound_device_changed = chosen.openal_device != global->openal_device;
    auto const chosen_hrtf = virtual_reality ? chosen.sound_hrtf_vr : chosen.sound_hrtf;
    auto const previous_hrtf = virtual_reality ? global->sound_hrtf_vr : global->sound_hrtf;
    auto restart_application = false;
    if ((virtual_reality && restart) || development_data_changed || graphics_api_changed) {
        engine::IntrusivePointer<engine::gui::MessageDialog> const question{new engine::gui::MessageDialog(
            "Setup", "Some changes will take effect after restarting the application.",
            engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon)};
        question->first_button->set_text("Restart Now");
        question->second_button->set_text("Later");
        restart_application = question->run_modal() == engine::gui::DialogResult::answered_yes;
        restart = !virtual_reality && restart;
    }
    if (restart_application && editor_instance != nullptr) {
        restart_application = editor_instance->query_close();
    }
    auto* const park = Park::instance();
    if (park != nullptr && !restart_application) {
        if (restart) {
            auto const buttons = engine::gui::MessageDialogFlag::ok_cancel | engine::gui::MessageDialogFlag::warning_icon;
            auto const answer = engine::gui::MessageDialog::show_modal("Setup", "Some changes require a restart which will close the currently loaded park.", &buttons);
            if (answer != engine::gui::DialogResult::accepted || (editor_instance != nullptr && !editor_instance->query_close())) {
                return;
            }
        } else if (chosen_texture_resolution != previous_texture_resolution) {
            inform("Texture Resolution will take effect when the next park is loaded.");
        }
    }
    if (chosen_ssao != previous_ssao) {
        render_targets_recreate_requested = 1;
    }
    global->assign(chosen);
    dialog.reset();
    update_telemetry_server();
    if (restart_application) {
        engine::log_at_level(engine::LogLevel::notice)("Application restart requested\n");
        restart_arguments = startup_parameters().restart_arguments(!graphics_api_changed);
        engine::Renderer::instance()->quit(0);
        return;
    }
    if (restart) {
        engine::Renderer::instance()->quit(true);
        return;
    }
    apply_settings();
    resize_render_targets();
    if (graphics_changed) {
        create_renderer_objects();
    }
    if (!virtual_reality && sound_device_changed) {
        if (auto* const layer = engine::SoundLayer::instance(); layer != nullptr) {
            auto const options = sound_device_options();
            layer->reopen_device(&global->openal_device, &options.flags, 0);
        }
    } else if (chosen_hrtf != previous_hrtf) {
        if (auto* const layer = engine::SoundLayer::instance(); layer != nullptr) {
            engine::SoundLayer* lock = nullptr;
            layer->set_hrtf(lock, virtual_reality ? global->sound_hrtf_vr : global->sound_hrtf);
            if (lock != nullptr) {
                lock->unlock();
            }
        }
    }
    if (park != nullptr) {
        if (chosen_background_quality != previous_background_quality) {
            engine::JobState job;
            engine::set_job_status(job, "Recreate Background", engine::JobStatusStyle::plain);
            park->recreate_background(job);
        }
        if (chosen_light_shaft_quality != previous_light_shaft_quality || graphics_changed) {
            context->update_light_shafts(true, multisampling_supported);
        }
    }
    if (editor_instance != nullptr) {
        editor_instance->obtain_views()->refresh_views();
    }
    std::int32_t temporal_samples = 1;
    if (global->fsaa == AntialiasingMode::smaa_temporal_2x) {
        temporal_samples = 2;
    }
    if (global->fsaa == AntialiasingMode::taa_and_smaa) {
        temporal_samples = 5;
    }
    if (main_view != nullptr) {
        main_view->reset_flags();
    }
    std::atomic_ref<std::int32_t>(engine::Renderer::pending_frames).fetch_add(temporal_samples, std::memory_order_relaxed);
}

namespace {
constexpr std::int32_t HALO_TEXTURE_SLOT = 0x2f;

constexpr auto halo_vertex_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::float_color | engine::DynamicVertexFlag::first_texcoord_two;

constexpr std::int32_t SAMPLE_COUNT_LIMIT = 10;

constexpr float SAMPLE_SCALE = 10.0f;

constexpr float EDGE_FADE_SCALE = 5.0000005f;

constexpr std::array<std::array<float, 2>, 10> SAMPLE_OFFSETS = {{
    {-0.356731f, -0.303934f},
    {-0.145954f, 0.374f},
    {0.516963f, -0.621716f},
    {-0.882115f, 0.0287393f},
    {-0.0182887f, -0.972603f},
    {0.556353f, -0.0804605f},
    {0.32701f, 0.668829f},
    {-0.211381f, 0.966749f},
    {-0.634708f, 0.57566f},
    {0.802459f, 0.541335f},
}};

struct RayDirection {
    engine::Vector3<float> direction;
    float distance = 0;
};

RayDirection ray_direction(float delta_x, float delta_y, float delta_z) {
    auto distance = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    if (distance < engine::small_magnitude_bound) {
        return {.direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f}, .distance = 0.0f};
    }
    auto const inverse = 1.0f / distance;
    return {.direction = {.x = delta_x * inverse, .y = delta_y * inverse, .z = delta_z * inverse}, .distance = distance};
}

float clamped_unit(float value) {
    return value > 0.0f ? std::fmin(value, 1.0f) : 0.0f;
}

std::int32_t halo_sample_count(engine::LightEntity const* light, engine::ViewState const* view_state, engine::Vector3<float> const& position) {
    if (!(light->sample_radius > 0.0f)) {
        return 1;
    }
    engine::Vector3<float> transformed;
    engine::transform_point_matrix4x3rm_dispatched(view_state->view, position, transformed);
    auto const depth = std::fabs(transformed.z);
    if (!(depth >= engine::small_magnitude_bound)) {
        return SAMPLE_COUNT_LIMIT;
    }
    auto const scaled_radius = light->sample_radius * SAMPLE_SCALE;
    auto const scaled_depth = depth / 250.0f;
    auto const ratio = scaled_radius / scaled_depth;
    auto const limited = std::fmin(ratio, SAMPLE_SCALE);
    auto const samples = ratio > 1.0f ? limited : 1.0f;
    return static_cast<std::int32_t>(samples);
}
}

float Main::sampled_visibility(engine::LightEntity const* light, engine::ViewState const* view_state, engine::Vector3<float> const& position,
                                 engine::Vector2<float> const& moved_xy, float moved_z, engine::Vector3<float> const& up, engine::Vector3<float> const& right) {
    auto const& camera = view_state->camera_position;
    auto const sample_count = halo_sample_count(light, view_state, position);
    engine::RayIntersection intersection(std::numeric_limits<float>::max());
    auto visibility = 0.0f;
    if (sample_count == 1) {
        auto const ray = ray_direction(moved_xy.x - camera.x, moved_xy.y - camera.y, moved_z - camera.z);
        intersection.distance = ray.distance;
        engine::Ray const light_ray = {.origin = camera, .direction = ray.direction};
        visibility = engine::intersect_scene(&intersection, &light_ray) ? 0.0f : 1.0f;
    } else if (sample_count >= 1) {
        auto const share = 1.0f / static_cast<float>(sample_count);
        for (std::int32_t index = 0; index < sample_count; ++index) {
            auto const first_offset = SAMPLE_OFFSETS[index][0];
            auto const second_offset = SAMPLE_OFFSETS[index][1];
            auto const scaled_first = first_offset * light->sample_radius;
            auto const scaled_second = second_offset * light->sample_radius;
            auto const up_z_part = scaled_first * up.z;
            auto const right_z_part = scaled_second * right.z;
            auto const base_z = moved_z - camera.z;
            auto const offset_z = base_z + up_z_part;
            auto const up_x_part = up.x * scaled_first;
            auto const up_y_part = up.y * scaled_first;
            auto const right_x_part = right.x * scaled_second;
            auto const right_y_part = right.y * scaled_second;
            auto const delta_x = (moved_xy.x - camera.x) + up_x_part;
            auto const delta_y = (moved_xy.y - camera.y) + up_y_part;
            auto const final_x = delta_x + right_x_part;
            auto const final_y = delta_y + right_y_part;
            auto const final_z = offset_z + right_z_part;
            auto const ray = ray_direction(final_x, final_y, final_z);
            intersection.distance = ray.distance;
            engine::Ray const light_ray = {.origin = camera, .direction = ray.direction};
            auto const contribution = engine::intersect_scene(&intersection, &light_ray) ? -0.0f : share;
            visibility = visibility + contribution;
        }
    }
    return visibility;
}

void Main::render_sun_effects(engine::RendererContext* context, Park* park, engine::ViewState* view_state) {
    auto const run_mode = engine::engine_time().mode;
    if (run_mode == engine::TimeServiceMode::running && mutable_settings()->lens_flares && park->sun != nullptr) {
        render_sun_lens_flares(park->sun.get(), context, view_state);
    }
    auto const& lights = engine::light_entity_lists()[0];
    if (lights.empty() || renderer_objects.light_halo_shader == nullptr || renderer_objects.halo_texture == nullptr) {
        return;
    }
    engine::Vector3<float> up;
    engine::Vector3<float> right;
    view_state->up_and_right(up, right);
    std::shared_ptr<engine::Texture> bound_texture;
    engine::DynamicDraw* draw = nullptr;
    auto primitives_open = false;
    auto const& camera = view_state->camera_position;
    for (auto const& entry : lights) {
        auto* const light = entry.get();
        if (!light->halo_enabled) {
            continue;
        }
        auto const type = light->type;
        if (type != engine::LightType::point && type != engine::LightType::spot) {
            continue;
        }
        auto const position = light->direction;
        auto const to_light = ray_direction(position.x - camera.x, position.y - camera.y, position.z - camera.z);
        auto const& direction = to_light.direction;
        auto intensity = 0.0f;
        if (run_mode == engine::TimeServiceMode::editor) {
            if (!light->directional) {
                continue;
            }
            if (light->color.x == 0.0f && light->color.y == 0.0f && light->color.z == 0.0f) {
                continue;
            }
            if (!engine::frustum_contains_point(&position, &view_state->frustum)) {
                continue;
            }
            auto const pull = light->camera_pull_distance;
            auto const pull_x = direction.x * pull;
            auto const pull_y = direction.y * pull;
            auto const pull_z = direction.z * pull;
            auto const moved_x = position.x - pull_x;
            auto const moved_y = position.y - pull_y;
            auto const moved_z = position.z - pull_z;
            auto const visibility = sampled_visibility(light, view_state, position, {.x = moved_x, .y = moved_y}, moved_z, up, right);
            auto const view_space = view_state->view.transform_homogeneous({.x = position.x, .y = position.y, .z = position.z, .w = 1.0f});
            auto const clip = view_state->projection * view_space;
            auto const fade_x = clamped_unit((1.0f - std::fabs(clip.x / clip.w)) * EDGE_FADE_SCALE);
            auto const fade_y = clamped_unit((1.0f - std::fabs(clip.y / clip.w)) * EDGE_FADE_SCALE);
            intensity = visibility * (fade_x * fade_y);
        } else {
            intensity = light->halo_intensity;
        }
        if (type == engine::LightType::spot && intensity > 0.0f) {
            auto const facing = engine::dot(light->size, direction);
            if (facing >= 0.0f) {
                continue;
            }
            intensity = intensity * (facing * facing);
        }
        if (!(intensity > 0.0f)) {
            continue;
        }
        if (draw == nullptr) {
            context->insert_marker("Halos...");
            auto flags = halo_vertex_flags;
            draw = engine::begin_dynamic_draw(context, renderer_objects.light_halo_shader.get(), &flags);
        }
        if (renderer_objects.halo_texture != bound_texture) {
            if (primitives_open) {
                draw->end_primitives();
            }
            bound_texture = renderer_objects.halo_texture;
            engine::set_global_texture(HALO_TEXTURE_SLOT, bound_texture);
            primitives_open = false;
        }
        auto const half_size = light->halo_size * 0.5f;
        auto const scaled_up = engine::Vector3<float>{.x = up.x * half_size, .y = half_size * up.y, .z = half_size * up.z};
        auto const scaled_right = engine::Vector3<float>{.x = half_size * right.x, .y = half_size * right.y, .z = half_size * right.z};
        auto const raised = engine::Vector3<float>{.x = scaled_up.x + position.x, .y = scaled_up.y + position.y, .z = scaled_up.z + position.z};
        auto const lowered = engine::Vector3<float>{.x = position.x - scaled_up.x, .y = position.y - scaled_up.y, .z = position.z - scaled_up.z};
        engine::Vector3<float> const raised_left = {
            .x = raised.x - scaled_right.x, .y = raised.y - scaled_right.y, .z = raised.z - scaled_right.z};
        engine::Vector3<float> const lowered_left = {
            .x = lowered.x - scaled_right.x, .y = lowered.y - scaled_right.y, .z = lowered.z - scaled_right.z};
        engine::Vector3<float> const lowered_right = {
            .x = scaled_right.x + lowered.x, .y = scaled_right.y + lowered.y, .z = scaled_right.z + lowered.z};
        engine::Vector3<float> const raised_right = {
            .x = scaled_right.x + raised.x, .y = scaled_right.y + raised.y, .z = scaled_right.z + raised.z};
        engine::TextureRotation const rotation(static_cast<double>(std::sqrt(to_light.distance) * 0.48f));
        if (!primitives_open) {
            draw->begin_primitives(engine::DynamicPrimitiveType::quads);
        }
        auto const alpha = intensity * light->halo_alpha_factor;
        draw->float_color = {
            .x = clamped_unit(light->color.x), .y = clamped_unit(light->color.y), .z = clamped_unit(light->color.z), .w = alpha};
        draw->current_color_type = engine::VertexColorFormat::floating_point;
        auto const& first_row = rotation.rows[0];
        auto const& second_row = rotation.rows[1];
        draw->first_texcoord = {(first_row[0] * 0.0f + first_row[1]) + first_row[3], (second_row[0] * 0.0f + second_row[1]) + second_row[3], 0.0f, 1.0f};
        draw->vertex_at(&raised_left.x);
        auto const lowered_first = first_row[1] * 0.0f;
        auto const lowered_second = second_row[1] * 0.0f;
        draw->first_texcoord = {first_row[3] + (first_row[0] * 0.0f + lowered_first), second_row[3] + (second_row[0] * 0.0f + lowered_second), 0.0f, 1.0f};
        draw->vertex_at(&lowered_left.x);
        auto const right_first = first_row[1] * 0.0f;
        auto const right_second = second_row[1] * 0.0f;
        auto const right_sum_x = first_row[0] + right_first;
        auto const right_sum_y = second_row[0] + right_second;
        draw->first_texcoord = {first_row[3] + right_sum_x, second_row[3] + right_sum_y, 0.0f, 1.0f};
        draw->vertex_at(&lowered_right.x);
        auto const corner_first = first_row[0] + first_row[1];
        auto const corner_second = second_row[0] + second_row[1];
        draw->first_texcoord = {corner_first + first_row[3], corner_second + second_row[3], 0.0f, 1.0f};
        draw->vertex_at(&raised_right.x);
        primitives_open = true;
    }
    if (draw != nullptr) {
        if (primitives_open) {
            draw->end_primitives();
        }
        engine::end_dynamic_draw(draw);
    }
    engine::release_global_textures(HALO_TEXTURE_SLOT, 1);
}

namespace {
std::int32_t video_export_file_counter = 0;

constexpr engine::TextureFlag render_texture_flags = engine::clamped_texture_flags;

constexpr engine::TextureFlag export_texture_flags = engine::TextureFlag::srgb | engine::clamped_texture_flags;

constexpr std::int32_t MAXIMUM_MOTION_BLUR_SAMPLES = 32;

constexpr std::uint8_t gui_mouse_mode_hidden = 1;

constexpr std::int32_t CUBE_FACE_COUNT = 6;

constexpr std::array<engine::CubeFace, 6> CUBE_FACES = {engine::CubeFace::right, engine::CubeFace::left,  engine::CubeFace::down,
                                                   engine::CubeFace::up,    engine::CubeFace::front, engine::CubeFace::back};

constexpr std::uint32_t cube_render_flags_mask = 0xfffffa3f;

constexpr std::uint32_t cube_alternate_render_flag = 0x100;

constexpr std::int32_t VIDEO_EXPORT_GLOBAL_TEXTURE = 0x2f;

constexpr auto video_export_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;

constexpr std::int32_t STEREO_CHANNEL_COUNT = 2;

constexpr std::array<double, 9> FRAME_DURATIONS = {1.0 / 24.0, 0.04, 0x1.1156f8c384071p-5, 1.0 / 30.0, 1.0 / 48.0,
                                                   0.02, 1.0 / 60.0, 0x1.55acb6f46508ep-5, 0x1.1156f8c384071p-6};

constexpr std::array<double, 9> INTERLACED_FRAME_DURATIONS = {1.0 / 48.0, 0.02, 0x1.1156f8c384071p-6, 1.0 / 60.0, 1.0 / 96.0,
                                                              0.01, 1.0 / 120.0, 0x1.55acb6f46508ep-6, 0x1.1156f8c384071p-7};
}

std::int32_t Main::clamp_export_dimension(std::int32_t value, std::int32_t maximum) {
    return value > 1 ? std::min(value, maximum) : 1;
}

engine::IntrusivePointer<engine::FrameBuffer> Main::build_single_texture_frame_buffer(engine::FrameBufferUsage usage, std::shared_ptr<engine::Texture> const& texture) {
    std::array<engine::FrameBufferElement, 1> elements;
    {
        auto const copy = texture;
        elements[0] = {.slot = engine::FrameBufferSlot::color0, .type = engine::FrameBufferElementType::texture, .render_buffer = {}, .texture = copy};
    }
    return engine::build_frame_buffer(usage, elements.size(), elements.data());
}

bool Main::create_conversion_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job, char const* shader_path) {
    auto material = engine::Material::create();
    {
        engine::FilePath const path(shader_path);
        auto source = engine::load_shader_source(job, path, nullptr);
        material->set_shader_source_moved(source);
    }
    {
        engine::FilePath const directory;
        auto flags = engine::ShaderFlag::screen_space;
        target = engine::create_material_shader(job, material.get(), directory, nullptr, &flags, 0);
    }
    return target != nullptr;
}

bool Main::start_video_export(engine::JobState& job) {
    if (video_export != nullptr) {
        return false;
    }
    if (settings()->video_export_width < 1) {
        return false;
    }
    if (settings()->video_export_height < 1) {
        return false;
    }
    engine::RendererContextAcquisition acquisition(engine::Renderer::instance());
    auto* const context = acquisition.lock.context;
    auto const previous_render_size = main_view->render_size;
    auto equirectangular = false;
    equirectangular = settings()->video_export_type == VideoExportType::equirectangular_360;
    if (stereo_mode()) {
        engine::log_leveled(engine::LogLevel::warning, "%s\n", "Video export not available in Stereo 3D mode");
        return false;
    }
    engine::FilePath path;
    std::string name;
    std::tm local;
    engine::System::current_local_time(nullptr, &local, nullptr, nullptr);
    auto const& directory = settings()->video_export_path.text.empty() ? default_browser_directory() : settings()->video_export_path;
    path.assign(directory);
    video_export = std::make_unique<VideoExport>();
    auto* const video = video_export.get();
    video->skipped_start_frames = 3;
    switch (settings()->video_export_format) {
    case VideoExportFormat::mov_raw:
        video->encoder = create_video_export_encoder_alternate(FrameFormat::rgb24, 0.0f);
        break;
    case VideoExportFormat::mov_png:
        video->encoder = create_video_export_encoder_alternate(FrameFormat::png, 0.0f);
        break;
    case VideoExportFormat::mov_yuv_422:
        video->encoder = create_video_export_encoder_alternate(FrameFormat::yuv422, 0.0f);
        break;
    case VideoExportFormat::avi_jpeg:
        video->encoder = create_video_export_encoder_standard(FrameFormat::jpeg, settings()->video_export_jpeg_quality);
        break;
    default:
        video->encoder = create_video_export_encoder_standard(FrameFormat::bitmap_rows, 0.0f);
        break;
    }
    video->pixel_reader = engine::Renderer::instance()->create_pixel_buffer_object();
    video->export_size = {.width = settings()->video_export_width, .height = settings()->video_export_height};
    std::int32_t maximum_size = 1;
    if (!equirectangular) {
        engine::Renderer::instance()->get_integer(engine::RendererInteger::maximum_texture_size, &maximum_size);
        video->export_size = {.width = clamp_export_dimension(video->export_size.width, maximum_size),
                              .height = clamp_export_dimension(video->export_size.height, maximum_size)};
    }
    video->encoder->adjust_size(&video->export_size.width, &video->export_size.height, settings()->video_export_interlace);
    auto const counter = video_export_file_counter;
    auto const* const extension = video->encoder->extension();
    engine::format_text(name, "video-%04d-%02d-%02d-%02d-%02d-%02d-%03d%s", local.tm_year + 0x76c, local.tm_mon + 1, local.tm_mday,
                      local.tm_hour, local.tm_min, local.tm_sec, counter % 1000, extension);
    video_export_file_counter = video_export_file_counter + 1;
    path.append_component(name.c_str());
    auto const frame_rate_index = static_cast<std::uint32_t>(settings()->video_export_frame_rate - 1);
    auto frame_duration = 1.0 / 15.0;
    auto interlaced_frame_duration = 1.0 / 30.0;
    if (frame_rate_index <= 8) {
        frame_duration = FRAME_DURATIONS[frame_rate_index];
        interlaced_frame_duration = INTERLACED_FRAME_DURATIONS[frame_rate_index];
    }
    fixed_step_duration = frame_duration;
    if (settings()->video_export_interlace != VideoInterlaceMode::progressive) {
        fixed_step_duration = interlaced_frame_duration;
    }
    video->swapped_channels = engine::Renderer::instance()->get_boolean(engine::RendererBoolean::bgra_read_preferred);
    video->swapped_channels = video->encoder->swapped_channels_for(video->swapped_channels);
    std::string error_text;
    auto fail = [&](bool encoder_error) {
        if (encoder_error) {
            error_text = video_export->encoder->error();
        }
        engine::log_leveled(engine::LogLevel::error, "%s\n", error_text.c_str());
        video_export.reset();
        return false;
    };
    if (video->export_size.width < 1 || video->export_size.height < 1) {
        engine::format_text(error_text, "Unsupported Video Export Size: %dx%d\n", settings()->video_export_width, settings()->video_export_height);
        return fail(false);
    }
    std::int32_t sample_count = 1;
    if (equirectangular) {
        engine::Renderer::instance()->get_integer(engine::RendererInteger::maximum_cube_map_size, &maximum_size);
        video->sun_shafts_overridden = true;
        auto const width_scale = static_cast<float>(video->export_size.width) * 0.66f;
        video->size.width = static_cast<std::int32_t>(engine::largest_power_of_two_below(static_cast<std::uint32_t>(width_scale)));
        auto const height_scale = static_cast<float>(video->export_size.height) * 0.66f;
        video->size.height = static_cast<std::int32_t>(engine::largest_power_of_two_below(static_cast<std::uint32_t>(height_scale)));
        auto const smaller = video->size.height < video->size.width ? video->size.height : video->size.width;
        auto const limited = std::min(smaller, maximum_size);
        auto const cube_size = smaller > 1 ? limited : 1;
        video->size = {.width = cube_size, .height = cube_size};
        auto flags = export_texture_flags;
        video->cube_render_texture = engine::create_cube_render_texture_secondary(cube_size, engine::PixelFormat::rgba8, &flags);
        if (video->cube_render_texture == nullptr) {
            error_text = "VideoExport: Failed to create cube render target texture";
            return fail(true);
        }
    } else {
        auto const requested_samples = settings()->video_export_motion_blur ? settings()->video_export_motion_blur_samples : 1;
        video->size = video->export_size;
        auto flags = render_texture_flags;
        video->render_texture = engine::create_render_texture(&video->size, engine::PixelFormat::rgba16_float, &flags, 0);
        sample_count = requested_samples < MAXIMUM_MOTION_BLUR_SAMPLES ? requested_samples : MAXIMUM_MOTION_BLUR_SAMPLES;
        if (video->render_texture == nullptr) {
            error_text = "VideoExport: Failed to create 2d render target texture";
            return fail(true);
        }
    }
    auto frame_buffers_created = true;
    {
        auto flags = export_texture_flags;
        auto const color = engine::create_render_texture(&video->export_size, engine::PixelFormat::rgba8, &flags, 0);
        if (color == nullptr) {
            error_text = "VideoExport: Failed to create render target";
            frame_buffers_created = false;
        } else {
            video->preview_frame_buffer = build_single_texture_frame_buffer(engine::FrameBufferUsage::postfx, color);
            if (video->preview_frame_buffer == nullptr) {
                error_text = "VideoExport: Failed to create frame buffer";
                frame_buffers_created = false;
            }
        }
    }
    if (!equirectangular) {
        video->render_frame_buffer = build_single_texture_frame_buffer(engine::FrameBufferUsage::video_export, video->render_texture);
        if (video->render_frame_buffer == nullptr) {
            error_text = "VideoExport: Failed to create frame buffer";
            frame_buffers_created = false;
        }
    }
    if (!frame_buffers_created) {
        return fail(true);
    }
    if (!create_conversion_shader(video->conversion_shader, job,
                                  equirectangular ? "base:data/shaders/posteffects/ve_equirectangular.nlrp" : "base:data/shaders/posteffects/ve_motionblur.nlrp")) {
        error_text = "VideoExport: Failed to create render state";
        return fail(true);
    }
    if (!create_conversion_shader(video->accumulate_shader, job, "base:data/shaders/posteffects/ve_accumulate.nlrp")) {
        error_text = "VideoExport: Failed to create render state";
        return fail(true);
    }
    video->frame_count = 0;
    video->motion_blur_samples = sample_count;
    video->shows_preview = false;
    video->frame_ready = false;
    auto const started = video->encoder->begin(&path, video->export_size.width, video->export_size.height, settings()->video_export_frame_rate,
                                               settings()->video_export_interlace, settings()->video_export_aspect, video->swapped_channels);
    if (!started) {
        return fail(true);
    }
    video->frame_phase = 0;
    video->frame_count = 0;
    video->shows_preview = false;
    video->frame_ready = false;
    if (!video->sun_shafts_overridden && video->motion_blur_samples != 1) {
        auto const samples = video->motion_blur_samples;
        auto const requested_exposure = settings()->video_export_motion_blur_exposure;
        auto const bounded_exposure = std::fmin(requested_exposure, 1.0f);
        auto const quarter = 0.25f;
        auto const exposure = requested_exposure > quarter ? bounded_exposure : quarter;
        auto const sample_float = static_cast<float>(samples);
        auto const skipped = sample_float / exposure - sample_float;
        auto const negative_rounding = -0.49999988f;
        auto const positive_rounding = 0.5f;
        auto const skipped_rounding = !(skipped >= 0.0f) ? negative_rounding : positive_rounding;
        auto const skipped_count = static_cast<std::int32_t>(skipped + skipped_rounding);
        auto const blur_sample_count = skipped_count > 0 ? skipped_count : 0;
        video->blur_sample_count = blur_sample_count;
        auto const degrees = exposure * 360.0f;
        auto const degrees_rounding = !(degrees >= 0.0f) ? negative_rounding : positive_rounding;
        auto const exposure_degrees = static_cast<std::int32_t>(degrees + degrees_rounding);
        engine::log_notice("Using Motion-Blur effect with %d samples and %d skip frames (exposure = %d degrees)\n", samples, blur_sample_count,
                         exposure_degrees);
        video->frame_cycle_length = video->blur_sample_count + samples;
        fixed_step_duration = fixed_step_duration / static_cast<double>(video->frame_cycle_length);
    } else {
        video->frame_cycle_length = 1;
        video->blur_sample_count = 0;
    }
    if (video->sun_shafts_overridden) {
        engine::set_engine_option(engine::EngineOption::sun_shafts, false);
    }
    engine::SoundLayer::instance()->set_loopback(true, video->encoder->audio_frequency());
    engine::log_notice("Start Video recording.\n");
    video->previous_occlusion_culling = software_occlusion_culling_mode();
    software_occlusion_culling_mode() = OcclusionCullingMode::off;
    video->occlusion_culling_overridden = true;
    video->previous_mouse_mode = set_gui_mouse_mode(gui_mouse_mode_hidden);
    video->vertical_sync_was_enabled =
        context->get_boolean(engine::RendererContextBoolean::vertical_sync);
    if (video->vertical_sync_was_enabled) {
        context->set_boolean(engine::RendererContextBoolean::vertical_sync, false);
        context->apply_settings();
    }
    video->previous_size = previous_render_size;
    if (video->size != video->previous_size) {
        resize_render_targets();
    }
    return true;
}

bool Main::start_video_recording() {
    engine::JobState job;
    auto const started = start_video_export(job);
    if (!started) {
        fixed_step_duration = 0;
    }
    return started;
}

void Main::stop_video_recording() {
    auto* const video = video_export.get();
    if (video != nullptr) {
        video->encoder->finish();
        set_gui_mouse_mode(static_cast<std::uint8_t>(video->previous_mouse_mode));
        auto const export_render_size = video->size;
        if (video->sun_shafts_overridden) {
            video->sun_shafts_overridden = false;
            engine::set_engine_option(engine::EngineOption::sun_shafts, settings()->sun_shafts);
        }
        if (video->occlusion_culling_overridden) {
            software_occlusion_culling_mode() = video->previous_occlusion_culling;
        }
        if (video->vertical_sync_was_enabled && !head_mounted_mode()) {
            engine::RendererContextLock const lock(engine::Renderer::instance());
            lock.context->set_boolean(engine::RendererContextBoolean::vertical_sync, true);
            lock.context->apply_settings();
        }
        auto const restored_size = video->previous_size;
        video_export.reset();
        engine::SoundLayer::instance()->set_loopback(false, 0);
        engine::log_notice("Video recording stopped.\n");
        if (export_render_size != restored_size) {
            resize_render_targets();
        }
        engine::gui::GuiLayout layout;
        engine::gui::Rect viewport;
        compute_gui_layout(&layout, &viewport);
        engine::gui::gui_parameters().apply_layout(&layout, &viewport);
    }
    fixed_step_duration = 0;
}

namespace {
engine::ViewportRectangle export_viewport(VideoExport const& video) {
    return {.x = 0, .y = 0, .width = video.export_size.width, .height = video.export_size.height};
}

engine::PixelFormat export_pixel_format(VideoExport const& video) {
    return video.swapped_channels ? engine::PixelFormat::bgra8 : engine::PixelFormat::rgba8;
}
}

void Main::draw_cube_conversion_quad(engine::DynamicDraw* draw, engine::Vector4<float> const& corners, float lower_v, float upper_v, bool clockwise) {
    constexpr engine::Vector2<float> THIRD_AND_FOURTH = {.x = 0.0f, .y = 1.0f};
    auto const vertex = [&](float u, float v, float x, float y) {
        draw->first_texcoord = {u, v, THIRD_AND_FOURTH.x, THIRD_AND_FOURTH.y};
        draw->vertex(x, y, 1.0f);
    };
    if (clockwise) {
        vertex(1.0f, lower_v, corners.y, corners.w);
        vertex(1.0f, upper_v, corners.y, corners.z);
        vertex(0.0f, upper_v, corners.x, corners.z);
        vertex(0.0f, lower_v, corners.x, corners.w);
        return;
    }
    vertex(0.0f, lower_v, corners.x, corners.w);
    vertex(0.0f, upper_v, corners.x, corners.z);
    vertex(1.0f, upper_v, corners.y, corners.z);
    vertex(1.0f, lower_v, corners.y, corners.w);
}

void Main::present_video_preview(engine::RendererContext* context) {
    if (video_export == nullptr) {
        return;
    }
    auto* const preview = video_export->preview_frame_buffer.get();
    if (preview == nullptr) {
        return;
    }
    if (!video_export->shows_preview) {
        return;
    }
    engine::gui::Rect const rectangle = {.x = 0, .y = 0, .width = preview->width, .height = preview->height};
    context->present_to_head_mounted_display(preview, engine::MirrorMode::fit, 0, true, rectangle);
}

void Main::convert_cube_frame(engine::RendererContext* context) {
    auto saved_target = context->retained_render_target();
    auto const saved_viewport = engine::current_viewport(context);
    auto const target_viewport = export_viewport(*video_export);
    engine::RenderTargetClear const bind_flag{};
    context->set_render_target(video_export->preview_frame_buffer.get(), &target_viewport, &bind_flag);
    auto const draw_flags = video_export_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, video_export->conversion_shader.get(), &draw_flags);
    engine::set_global_texture(VIDEO_EXPORT_GLOBAL_TEXTURE, video_export->cube_render_texture);
    auto const swapped = engine::RendererStaticFlags::instance().frame_logging_supported;
    auto const lower_v = swapped ? 1.0f : 0.0f;
    auto const upper_v = swapped ? 0.0f : 1.0f;
    engine::Vector4<float> corners = {.x = -1.0f, .y = 1.0f, .z = -1.0f, .w = 1.0f};
    if (engine::RendererStaticFlags::instance().frame_latency_control_available) {
        auto const horizontal = -1.0f / static_cast<float>(target_viewport.width);
        auto const vertical = 1.0f / static_cast<float>(target_viewport.height);
        corners = {.x = horizontal + -1.0f, .y = horizontal + 1.0f, .z = vertical + -1.0f, .w = vertical + 1.0f};
    }
    draw->begin_primitives(engine::DynamicPrimitiveType::quads);
    draw_cube_conversion_quad(draw, corners, lower_v, upper_v, engine::RendererStaticFlags::instance().front_face_clockwise);
    draw->end_primitives();
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIDEO_EXPORT_GLOBAL_TEXTURE, 1);
    engine::RenderTargetClear const restore_flag{};
    context->set_render_target(static_cast<engine::FrameBuffer*>(saved_target.get()), &saved_viewport, &restore_flag);
    video_export->shows_preview = true;
    video_export->frame_ready = true;
}

void Main::accumulate_motion_blur_frame(engine::RendererContext* context) {
    auto saved_target = context->retained_render_target();
    auto const saved_viewport = engine::current_viewport(context);
    auto const render_viewport = export_viewport(*video_export);
    engine::gui::Rect const texture_viewport = {.x = 0, .y = 0, .width = video_export->size.width, .height = video_export->size.height};
    engine::gui::Size const target_size = video_export->export_size;
    engine::gui::Size const texture_size = video_export->size;
    engine::RenderTargetClear const bind_flag{};
    context->set_render_target(video_export->render_frame_buffer.get(), &render_viewport, &bind_flag);
    if (video_export->frame_count == 0) {
        auto const buffers = engine::ClearBuffer::color;
        context->clear(&buffers, 0xff000000, 0);
    }
    auto const draw_flags = video_export_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, video_export->accumulate_shader.get(), &draw_flags);
    engine::set_global_texture(VIDEO_EXPORT_GLOBAL_TEXTURE, main_view->postfx_textures[main_view->postfx_current_index]);
    draw->draw_fullscreen_triangle(target_size, texture_size, &texture_viewport);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIDEO_EXPORT_GLOBAL_TEXTURE, 1);
    engine::RenderTargetClear const restore_flag{};
    context->set_render_target(static_cast<engine::FrameBuffer*>(saved_target.get()), &saved_viewport, &restore_flag);
}

void Main::convert_motion_blur_frame(engine::RendererContext* context) {
    auto saved_target = context->retained_render_target();
    auto const saved_viewport = engine::current_viewport(context);
    ASSERT(video_export->size.width == video_export->export_size.width && video_export->size.height == video_export->export_size.height);
    auto const size = video_export->size;
    engine::ViewportRectangle const target_viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    engine::gui::Size const target_size = size;
    engine::gui::Size const texture_size = size;
    engine::gui::Rect const texture_viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
    engine::RenderTargetClear const bind_flag{};
    context->set_render_target(video_export->preview_frame_buffer.get(), &target_viewport, &bind_flag);
    auto const draw_flags = video_export_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, video_export->conversion_shader.get(), &draw_flags);
    engine::set_global_texture(VIDEO_EXPORT_GLOBAL_TEXTURE, video_export->render_texture);
    engine::mutable_program_environment_parameters()[0] = {.x = 1.0f / static_cast<float>(video_export->motion_blur_samples), .y = 0.0f, .z = 0.0f, .w = 0.0f};
    draw->draw_fullscreen_triangle(target_size, texture_size, &texture_viewport);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIDEO_EXPORT_GLOBAL_TEXTURE, 1);
    engine::RenderTargetClear const restore_flag{};
    context->set_render_target(static_cast<engine::FrameBuffer*>(saved_target.get()), &saved_viewport, &restore_flag);
    video_export->shows_preview = true;
    auto const read_viewport = export_viewport(*video_export);
    if (video_export->pixel_reader->start_read(context, video_export->preview_frame_buffer.get(), 0, &read_viewport,
                        export_pixel_format(*video_export), false)) {
        video_export->frame_ready = true;
    }
}

void Main::render_video_frame(engine::RendererContext* context, engine::gui::Size const* render_size) {
    ASSERT(video_export != nullptr);
    engine::RenderFrameParameters parameters;
    engine::gui::Rect const rectangle = {.x = (render_size->width - video_export->size.width) / 2,
                                       .y = (render_size->height - video_export->size.height) / 2,
                                       .width = video_export->size.width,
                                       .height = video_export->size.height};
    parameters.frame_flags |= engine::RenderFrameFlag::own_clear_color;
    parameters.clear_color = 0xff000000;
    parameters.viewport = rectangle;
    if (video_export->sun_shafts_overridden) {
        parameters.frame_flags |= engine::RenderFrameFlag::own_clear_color | engine::RenderFrameFlag::without_gui;
        auto const original_render_flags = parameters.render_flags;
        parameters.render_flags = original_render_flags & cube_render_flags_mask;
        for (std::int32_t face = 0; face < CUBE_FACE_COUNT; ++face) {
            parameters.cube_face = CUBE_FACES[static_cast<std::size_t>(face)];
            if (face != 0 && (original_render_flags & cube_alternate_render_flag) != 0) {
                if (face == 4) {
                    parameters.render_flags |= cube_alternate_render_flag;
                } else {
                    parameters.render_flags &= ~cube_alternate_render_flag;
                }
            }
            render_scene(context, &parameters, false, settings()->high_lod_video_export, RenderTarget::video_cube_face);
            auto* const view = main_view.get();
            auto face_index = face;
            auto const swapped = engine::RendererStaticFlags::instance().frame_logging_supported;
            if (face == 2) {
                face_index = swapped ? 3 : 2;
            } else if (face == 3) {
                face_index = swapped ? 2 : 3;
            }
            context->copy_frame_buffer_to_texture(view->postfx_frame_buffers[view->postfx_current_index].get(), &rectangle, 0, 0,
                                video_export->cube_render_texture.get(), 0, face_index);
        }
        if (video_export->frame_ready && video_export->skipped_start_frames != 0) {
            video_export->frame_ready = false;
            video_export->discard_frame_audio();
            --video_export->skipped_start_frames;
        } else if (video_export->frame_ready) {
            video_export->frame_ready = false;
            auto const frame = video_export->encoder->next_frame();
            if (frame.pixels == nullptr) {
                stop_video_recording();
                present_video_preview(context);
                return;
            }
            engine::SoundLayer::instance()->render_loopback(STEREO_CHANNEL_COUNT, frame.sample_count, frame.samples);
            auto const read_viewport = export_viewport(*video_export);
            if (video_export->pixel_reader->start_read(context, video_export->preview_frame_buffer.get(), 0, &read_viewport,
                                export_pixel_format(*video_export), false)) {
                video_export->pixel_reader->finish_read(context, false, frame.pixels);
            }
            video_export->encoder->commit_frame();
        }
        convert_cube_frame(context);
        present_video_preview(context);
        return;
    }
    ASSERT(video_export->size.width == video_export->export_size.width && video_export->size.height == video_export->export_size.height);
    render_scene(context, &parameters, false, settings()->high_lod_video_export, RenderTarget::video_frame);
    accumulate_motion_blur_frame(context);
    auto const next_frame_count = video_export->frame_count + 1;
    video_export->frame_count = next_frame_count;
    if (next_frame_count != video_export->motion_blur_samples) {
        present_video_preview(context);
        return;
    }
    if (video_export->frame_ready && video_export->skipped_start_frames != 0) {
        video_export->frame_ready = false;
        video_export->discard_frame_audio();
        --video_export->skipped_start_frames;
    } else if (video_export->frame_ready) {
        video_export->frame_ready = false;
        auto const frame = video_export->encoder->next_frame();
        if (frame.pixels == nullptr) {
            stop_video_recording();
            present_video_preview(context);
            return;
        }
        engine::SoundLayer::instance()->render_loopback(STEREO_CHANNEL_COUNT, frame.sample_count, frame.samples);
        while (!video_export->pixel_reader->finish_read(context, false, frame.pixels)) {
            engine::System::sleep(1);
        }
        video_export->encoder->commit_frame();
    }
    video_export->frame_count = 0;
    convert_motion_blur_frame(context);
    present_video_preview(context);
}

namespace {
constexpr auto RAY_SCALE = 2.2f;

constexpr auto REVERSED_RAY_SCALE = -2.2f;

constexpr auto BOX_EXTENT_SCALE = 0.1f;

struct RaySelection {
    bool active = false;
    float distance = std::numeric_limits<float>::max();

    void select_nearest(NLInteractionObject*& slot, NLInteractionObject* object, float candidate_distance) {
        if (candidate_distance < distance) {
            slot = object;
            distance = candidate_distance;
        }
    }
};
}

void Main::render_menu_overlay(engine::StereoViewSetup* setup, engine::ViewState* view_state, MainMenuHolder* menu) {
    auto& pointed = PointedObject::instance();
    pointed.release();
    if (attraction_mode()) {
        return;
    }
    std::array<NLInteractionObject*, 2> selected = {};
    pointed.release();
    RaySelection first_ray;
    RaySelection second_ray;
    bool head_mounted = false;
    MenuPointerRays rays;
    if (menu != nullptr && main_menu_holder_active(menu)) {
        rays = menu_pointer_rays(menu);
        first_ray.active = rays.first_type != PointerRayType::none;
        second_ray.active = rays.second_type != PointerRayType::none;
        head_mounted = true;
    }
    auto& lock = registered_interaction_objects_lock();
    lock.lock();
    auto const finish = [&] {
        if (head_mounted) {
            menu->apply_menu_pointer_selection(&selected, &rays);
        }
        lock.unlock();
    };
    auto& objects = registered_interaction_objects();
    if (objects.empty()) {
        finish();
        return;
    }
    auto pointer_source = PointerSource::none;
    bool has_direction = false;
    engine::Vector3<float> direction;
    if (!head_mounted) {
        if (gui_mouse_captured()) {
            engine::gui::GuiPointerState pointer;
            pointer.read();
            auto const pointer_x = pointer.position.x;
            auto const pointer_y = pointer.position.y;
            auto const width = engine::gui::screen_size()->width;
            auto const height = engine::gui::screen_size()->height;
            if (pointer_x >= 0 && width > pointer_x && pointer_y >= 0 && height > pointer_y) {
                auto const& tangents = view_state->secondary_tangents;
                auto const horizontal = tangents.x < tangents.y ? tangents.y : tangents.x;
                auto const vertical = tangents.z < tangents.w ? tangents.w : tangents.z;
                auto const normalized_x = static_cast<float>(pointer_x) / static_cast<float>(width);
                auto const normalized_y = static_cast<float>(pointer_y) / static_cast<float>(height);
                auto const scaled_x = (static_cast<double>(normalized_x) + -0.5) * static_cast<double>(horizontal);
                auto const scaled_y = (static_cast<double>(normalized_y) + -0.5) * static_cast<double>(-vertical);
                engine::Vector3<float> const pointer_ray = {
                    .x = static_cast<float>(scaled_x + scaled_x), .y = static_cast<float>(scaled_y + scaled_y), .z = -1.0f};
                auto const rotated = setup->head_camera.rotate_vector(pointer_ray);
                auto const squared_length = engine::fused_dot(rotated, rotated);
                if (squared_length > FLT_MIN) {
                    auto const length = std::sqrt(squared_length);
                    if (!(length < 0x1p-22f)) {
                        auto const inverse = 1.0f / length;
                        direction = {.x = (rotated.x * inverse) * RAY_SCALE,
                                     .y = (rotated.y * inverse) * RAY_SCALE,
                                     .z = (rotated.z * inverse) * RAY_SCALE};
                    } else {
                        direction = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
                    }
                    pointer_source = PointerSource::mouse;
                    has_direction = true;
                }
            }
        } else {
            direction = {.x = setup->head_camera.rows[0][2] * REVERSED_RAY_SCALE,
                         .y = setup->head_camera.rows[1][2] * REVERSED_RAY_SCALE,
                         .z = setup->head_camera.rows[2][2] * REVERSED_RAY_SCALE};
            pointer_source = PointerSource::head_direction;
            has_direction = true;
        }
    }
    if (!has_direction && !first_ray.active && !second_ray.active) {
        finish();
        return;
    }
    if (objects.empty()) {
        finish();
        return;
    }
    NLInteractionObject* best = nullptr;
    auto const& camera_position = setup->head_position;
    auto best_distance = std::numeric_limits<float>::max();
    for (auto* const entry : objects) {
        auto* const object = static_cast<NLInteractionObject*>(entry);
        auto state = PointingState::out_of_range;
        if (object->active != 0 && (object->type == InteractionObjectType::sphere || object->type == InteractionObjectType::box)) {
            auto const& matrix = object->transformation;
            engine::Vector3<float> const position = {.x = matrix.rows[0][3], .y = matrix.rows[1][3], .z = matrix.rows[2][3]};
            if (!(engine::squared_distance(camera_position, position) > 4.84f)) {
                if (object->type == InteractionObjectType::sphere) {
                    if (has_direction) {
                        float parameter;
                        auto const distance = engine::squared_distance_to_segment(position, camera_position, direction, parameter);
                        auto const radius = object->radius_squared;
                        if (!(distance < 0.36f) && !(distance < radius)) {
                            state = PointingState::out_of_range;
                        } else if (!(distance < best_distance)) {
                            state = PointingState::in_range;
                        } else {
                            state = PointingState::in_range;
                            if (distance <= radius) {
                                state = object->enabled ? PointingState::pointed_enabled : PointingState::pointed_disabled;
                            }
                            best = object;
                            best_distance = distance;
                        }
                    }
                    if (first_ray.active) {
                        first_ray.select_nearest(selected[0], object, engine::squared_distance(rays.first_position, position));
                    }
                    if (second_ray.active) {
                        second_ray.select_nearest(selected[1], object, engine::squared_distance(rays.second_position, position));
                    }
                } else {
                    engine::OrientedBoundingBox const local_box = {.center = {.x = 0.0f, .y = 0.0f, .z = 0.0f},
                                                                 .half_extents = {.x = object->extents.x * BOX_EXTENT_SCALE,
                                                                                  .y = object->extents.y * BOX_EXTENT_SCALE,
                                                                                  .z = object->extents.z * BOX_EXTENT_SCALE},
                                                                 .axes = {{{.x = 1.0f, .y = 0.0f, .z = 0.0f},
                                                                           {.x = 0.0f, .y = 1.0f, .z = 0.0f},
                                                                           {.x = 0.0f, .y = 0.0f, .z = 1.0f}}}};
                    auto const box = local_box.transformed(matrix);
                    if (first_ray.active) {
                        first_ray.select_nearest(selected[0], object, box.squared_distance_to(rays.first_position));
                    }
                    if (second_ray.active) {
                        second_ray.select_nearest(selected[1], object, box.squared_distance_to(rays.second_position));
                    }
                }
            }
        }
        if (object->pointing_state != state) {
            object->pointing_state = state;
        }
    }
    if (best != nullptr) {
        if (pointed.object.get() != best) {
            pointed.object = engine::IntrusivePointer<engine::RefObject>::retained(best);
        }
        pointed.source = pointer_source;
    }
    finish();
}

void Main::show_recenter_hint() {
    auto const* const current_settings = settings();
    if (current_settings == nullptr) {
        return;
    }
    auto const* const command = current_settings->command_list.find_command(static_cast<std::uint8_t>(PlayCommand::recenter_vr));
    if (command == nullptr) {
        return;
    }
    auto menu_active = false;
    auto controllers_ready = false;
    if (head_mounted_main_menu != nullptr) {
        head_mounted_main_menu->update(frame_start_milliseconds);
        menu_active = main_menu_holder_active(head_mounted_main_menu.get());
        controllers_ready = controller_input_active && !menu_active;
    } else {
        controllers_ready = controller_input_active;
    }
    std::string key_text;
    command->input_text(key_text, true);
    if (menu_active || controllers_ready || !key_text.empty()) {
        auto* const queue = MainCommandQueue::instance();
        queue->push_message_options();
        auto& options = queue->options[static_cast<std::size_t>(queue->options_depth)];
        options.duration = 0x2710;
        options.centered = true;
        if (menu_active) {
            if (head_mounted_view_mirrored) {
                input_activity();
                auto const glyph = controller_action_glyph(nullptr, ControllerButton::right_stick_click, true);
                queue->post_glyph_hint(glyph, "Press %s for Recenter VR", "Press Right Thumb Button for Recenter VR");
            }
        } else if (controllers_ready) {
            auto const glyph = action_glyph(input_activity(), ControllerAction::recenter, true);
            queue->post_glyph_hint(glyph, "Press %s for Recenter VR", "Press Right Thumb Button for Recenter VR");
        } else {
            queue->post_message_format("Press %s for Recenter VR", key_text.c_str());
        }
        queue->pop_message_options();
    }
    if (timedemo_statistics != nullptr) {
        return;
    }
    auto* const display = engine::head_mounted_display();
    if (display == nullptr) {
        return;
    }
    display->recenter();
    if (auto* const views = play_views_instance(); views != nullptr) {
        views->reset_view_pitches();
    }
}

void Main::toggle_video_export() {
    if (video_export != nullptr) {
        stop_video_recording();
        return;
    }
    start_video_recording();
}

namespace {
constexpr std::uint32_t antialiasing_render_flag = 0x20;

constexpr std::uint32_t temporal_antialiasing_render_flag = 0x8000;

constexpr std::uint32_t cleared_render_flag = 0x2000;

constexpr std::uint32_t forced_render_flag = 0x200;

constexpr auto restored_view_state_flags = engine::ViewStateFlag::own_clear_color | engine::ViewStateFlag::gui;

constexpr float MINIMUM_VIDEO_ASPECT = 0.1f;

engine::ViewportRectangle const* viewport_rectangle(engine::RenderFrameParameters const* parameters) {
    return &parameters->viewport;
}

float video_export_aspect(VideoExport const& video) {
    auto const requested = mutable_settings()->video_export_aspect;
    auto const height = video.encoder->frame_height();
    if (height == 0) {
        return 1.0f;
    }
    auto const clamped = requested > MINIMUM_VIDEO_ASPECT ? std::fmin(requested, 10.0f) : MINIMUM_VIDEO_ASPECT;
    auto const width = video.encoder->frame_width();
    return clamped * (static_cast<float>(width) / static_cast<float>(height));
}

float frame_aspect(Main const& main, engine::RenderFrameParameters const* parameters) {
    if (main.video_export != nullptr) {
        return video_export_aspect(*main.video_export);
    }
    if (has_flag(parameters->frame_flags, engine::RenderFrameFlag::stereo)) {
        return 1.0f;
    }
    return aspect_ratio(mutable_settings()->aspect_mode, parameters->viewport.width, parameters->viewport.height);
}

std::uint32_t frame_render_flags(engine::RenderFrameParameters const* parameters) {
    auto flags = parameters->render_flags;
    if ((flags & antialiasing_render_flag) == 0) {
        return flags;
    }
    auto const mode = mutable_settings()->fsaa;
    flags = (flags & ~antialiasing_render_flag) | (mode == AntialiasingMode::smaa_1x ? antialiasing_render_flag : 0);
    if ((parameters->render_flags & temporal_antialiasing_render_flag) == 0) {
        return flags;
    }
    auto const temporal = mode == AntialiasingMode::smaa_temporal_2x || mode == AntialiasingMode::taa_and_smaa;
    return (flags & ~temporal_antialiasing_render_flag) | (temporal ? temporal_antialiasing_render_flag : 0);
}

std::uint32_t frame_object_mask(engine::RenderFrameParameters const* parameters) {
    auto const state = application_state();
    if (state == ApplicationState::entering_play || state == ApplicationState::loading || rendered_park == nullptr) {
        return 0;
    }
    return parameters->object_mask;
}

bool renders_play_frame(ApplicationState state) {
    return state == ApplicationState::menu || state == ApplicationState::loading || state == ApplicationState::entering_play ||
           state == ApplicationState::play || state == ApplicationState::dialog || state == ApplicationState::video_intro;
}

bool renders_menu_overlay(RenderTarget target, engine::RenderFrameParameters const* parameters) {
    if (target != RenderTarget::video_frame && target != RenderTarget::main_view) {
        return false;
    }
    auto const state = application_state();
    return state == ApplicationState::play || (state == ApplicationState::menu && has_flag(parameters->frame_flags, engine::RenderFrameFlag::head_mounted));
}
}

void Main::render_flat_gui(engine::RendererContext* context) const {
    engine::gui::GuiRenderParameters gui_parameters;
    gui_parameters.mirrors_head_mounted = false;
    if (auto* const queue = MainCommandQueue::instance(); queue != nullptr) {
        queue->synchronize();
    }
    compute_gui_layout(&gui_parameters.layout, &gui_parameters.viewport);
    gui_parameters.view_transform = engine::Matrix4x3rm<float>::identity();
    gui_parameters.head_transform = engine::Matrix4x3rm<float>::identity();
    gui_parameters.has_transforms = true;
    gui_parameters.mirrors_head_mounted = gui_layout_pending;
    engine::gui::render(context, &gui_parameters, false);
}

namespace {
void render_gui_after_present(Main const& main, engine::RendererContext* context, engine::MainView const& view) {
    auto const& window = engine::back_buffer_size();
    engine::ViewportRectangle const full_window = {.x = 0, .y = 0, .width = window.width, .height = window.height};
    engine::RenderTargetClear const clear_buffers{};
    context->set_render_target(nullptr, &full_window, &clear_buffers);
    auto& bits = engine::render_target_attachment_bits;
    bits = engine::with_frame_buffer_usage(bits, static_cast<engine::FrameBufferUsage>(view.current_postfx_frame_buffer()->attachment_bits));
    main.render_flat_gui(context);
    bits = engine::with_frame_buffer_usage(bits, engine::FrameBufferUsage::none);
}
}

void Main::render_editor_frame(engine::RendererContext* context, engine::MainView& view, engine::RenderFrameParameters* parameters) const {
    editor_instance->render_view(context, &view, parameters);
    engine::RenderTargetClear const clear_buffers{};
    context->set_render_target(view.current_postfx_frame_buffer(), viewport_rectangle(parameters), &clear_buffers);
    if (!has_flag(parameters->frame_flags, engine::RenderFrameFlag::without_gui)) {
        render_flat_gui(context);
    }
    context->present_to_head_mounted_display(view.current_postfx_frame_buffer(), engine::MirrorMode::fit, 0, 1, parameters->viewport);
}

void Main::render_play_frame(engine::RendererContext* context, engine::MainView& view, engine::RenderFrameParameters* parameters, bool play_prepared,
                               RenderTarget target) const {
    auto* const views = play_views_instance();
    auto& view_state = views->perspective_view.view_state;
    auto const saved_clear_color = view_state.clear_color;
    auto const saved_state_flags = view_state.flags;
    auto const aspect = frame_aspect(*this, parameters);
    auto const render_flags = frame_render_flags(parameters);
    auto const object_mask = frame_object_mask(parameters);
    auto state_flags = with_flag(view_state.flags, engine::ViewStateFlag::own_clear_color, has_flag(parameters->frame_flags, engine::RenderFrameFlag::own_clear_color));
    view_state.flags = state_flags;
    view_state.clear_color = parameters->clear_color;
    view_state.render_flags = (render_flags & ~cleared_render_flag) | forced_render_flag;
    view_state.render_layer_mask = object_mask;
    view_state.flags = with_flag(state_flags, engine::ViewStateFlag::gui, !has_flag(parameters->frame_flags, engine::RenderFrameFlag::without_gui));
    auto* const setup = &views->camera_setup;
    if (!play_prepared) {
        prepare_scene_frame();
        auto* const display = has_flag(parameters->frame_flags, engine::RenderFrameFlag::head_mounted) ? engine::head_mounted_display() : nullptr;
        FrameAverager::instance()->prepare_play_views(views, Play::instance(), parameters, true, display, setup, &view_state);
    }
    auto const size = view.size;
    auto const render_size = view.render_size;
    update_play_view_camera(aspect, FrameAverager::instance(), views, parameters, &size, &render_size, setup, &view_state);
    if (renders_menu_overlay(target, parameters)) {
        render_menu_overlay(setup, &view_state, head_mounted_main_menu.get());
    }
    if (!has_flag(parameters->frame_flags, engine::RenderFrameFlag::head_mounted) || head_mounted_frame_begun() || head_mounted_frame_asynchronous()) {
        engine::render_view(context, &view_state, &view, setup, true);
        if (target == RenderTarget::main_view && !has_flag(parameters->frame_flags, engine::RenderFrameFlag::without_gui) && gui_drawn_after_present()) {
            render_gui_after_present(*this, context, view);
        }
    } else {
        engine::System::sleep(50);
    }
    view_state.clear_color = saved_clear_color;
    view_state.flags = (view_state.flags & ~restored_view_state_flags) | (saved_state_flags & restored_view_state_flags);
}

void Main::render_scene(engine::RendererContext* context, engine::RenderFrameParameters* parameters, bool play_prepared, bool reset_exposure,
                          RenderTarget target) {
    if (engine::in_render) {
        log_fatal_message("NLMain::renderScene called while in render");
        std::abort();
    }
    auto const saved_offset = level_of_detail_offset;
    auto const saved_distance = level_of_detail_distance();
    if (reset_exposure) {
        level_of_detail_offset = 0;
        level_of_detail_distance() = 0;
    }
    auto* const view = target == RenderTarget::cube_map_screenshot ? alternate_view.get() : main_view.get();
    ASSERT(view != nullptr);
    auto const state = application_state();
    if (renders_play_frame(state)) {
        render_play_frame(context, *view, parameters, play_prepared, target);
    } else if (state == ApplicationState::editor) {
        render_editor_frame(context, *view, parameters);
    }
    level_of_detail_offset = saved_offset;
    level_of_detail_distance() = saved_distance;
}

bool Main::antialiasing_supported() const {
    return antialiasing_modes_supported[0] || antialiasing_modes_supported[1] || antialiasing_modes_supported[2];
}

std::optional<char const*> Main::sample_count_define(std::int32_t mode) const {
    switch (mode) {
    case 1:
        if (!antialiasing_modes_supported[0]) {
            return std::nullopt;
        }
        return "MSAA_2X";
    case 2:
        if (!antialiasing_modes_supported[1]) {
            return std::nullopt;
        }
        return "MSAA_4X";
    case 3:
        if (!antialiasing_modes_supported[2]) {
            return std::nullopt;
        }
        return "MSAA_8X";
    default:
        engine::throw_runtime_exception("unknown msaa mode");
    }
}

void Main::build_point_light_volumes(std::size_t mode) {
    context->point_light_outside_volumes[mode].clear();
    context->point_light_inside_volumes[mode].clear();
    context->point_light_outside_volumes[mode].build(&renderer_objects.point_light_outside_shaders[mode], false);
    context->point_light_inside_volumes[mode].build(&renderer_objects.point_light_inside_shaders[mode], true);
}

void Main::recreate_caustics_manager(engine::JobState& job) {
    caustics_manager.reset();
    caustics_manager.reset(new CausticsManager());
    caustics_manager->load(job);
}

void Main::recreate_particle_lighting() {
    particle_lighting.reset();
    particle_lighting = std::make_unique<ParticleLighting>();
}

void Main::recreate_spot_volume_helper(engine::JobState&) {
    context->park_loaded_listener.reset();
    context->park_loaded_listener = std::make_unique<ParkLoadedListener>();
}

namespace {
constexpr std::int32_t CLOUD_TEXTURE_FIRST_SLOT = 0x2f;

constexpr std::int32_t CLOUD_TEXTURE_SECOND_SLOT = 0x30;

constexpr std::int32_t CLOUD_TEXTURE_COUNT = 2;

void place_cloud_object(engine::GameObject* object, engine::Matrix4x3rm<float> const& transform) {
    static_cast<engine::MovingObject*>(object)->set_local_frame(&transform);
    object->update_hierarchy(true, false, 0);
}
}

void Main::render_cloud_object(engine::RendererContext* context, engine::ViewState* view_state, engine::GameObject* object) {
    object->render_tree(view_state, true);
    engine::flush_render_queue(context);
    engine::flush_render_queue_layers(context);
}

void Main::render_background_scene_objects(engine::RendererContext* context, engine::ViewState* view_state, Park* park, bool primary_pass, bool depth_only) {
    context->set_depth_range(1.0f, 1.0f);
    auto* const day_sim = park->day_sim.get();
    auto* const environment = park->environment.get();
    auto* const sun = park->sun.get();
    auto renders_sun = false;
    if (day_sim != nullptr) {
        day_sim->skybox_computation.render(context, view_state);
        renders_sun = sun != nullptr;
    } else {
        if (park->sky_object != nullptr) {
            if (auto* const dome = park->sky_object->object.get()) {
                auto const& camera = view_state->camera_position;
                engine::Matrix4x3rm<float> transform = {.rows = {{{1.0f, 0.0f, 0.0f, camera.x}, {0.0f, 1.0f, 0.0f, camera.y}, {0.0f, 0.0f, 1.0f, camera.z}}}};
                dome->set_local_frame(&transform);
                dome->render_tree(view_state, true);
            }
            engine::flush_render_queue(context);
            engine::flush_render_queue_layers(context);
        }
        if (environment->sun_render != 0 && sun != nullptr) {
            sun->flare_intensity = 1.0f;
            sun->glow_intensity = 0.0f;
            sun->glow_extent = {.x = 0.0f, .y = 0.0f};
            renders_sun = true;
        }
    }
    if (renders_sun) {
        auto lens_flares_enabled = false;
        if (primary_pass && depth_only && settings() != nullptr) {
            lens_flares_enabled = settings()->lens_flares != 0;
        }
        prepare_sun_render(sun, view_state, lens_flares_enabled);
        render_sun(sun, context, view_state);
    }
    if (day_sim != nullptr || environment->moon_render != 0) {
        auto* const moon = static_cast<engine::MoonEntity*>(park->moon.get());
        if (moon != nullptr) {
            if (day_sim == nullptr) {
                moon->intensity = std::fmax(environment->moon_intensity, 0.0f);
            }
            render_moon(moon, context, view_state);
        }
    }
    if (park->weather != nullptr) {
        park->weather->render_weather_effects(context, view_state);
    }
    auto shared_with_first_retained = false;
    auto* const first_cloud = park->first_cloud_object(&shared_with_first_retained);
    auto* const second_cloud = park->retained_objects[2].get();
    if (first_cloud != nullptr || second_cloud != nullptr) {
        engine::Matrix4x3rm<float> transform;
        auto uniform_scale = false;
        park->cloud_layer_transform(&view_state->camera_position, &transform, &uniform_scale);
        if (first_cloud != nullptr) {
            context->insert_marker("clouds1");
            place_cloud_object(static_cast<engine::GameObject*>(first_cloud), transform);
            auto* const owned_object = park->owned_object.get();
            if (shared_with_first_retained && owned_object != nullptr) {
                owned_object->compute_sky_parameters(std::span(engine::mutable_program_environment_parameters()).first<8>(), true, engine::camera_offset().y);
                engine::set_global_texture(CLOUD_TEXTURE_FIRST_SLOT, owned_object->first_shared);
                engine::set_global_texture(CLOUD_TEXTURE_SECOND_SLOT, owned_object->second_shared);
            }
            render_cloud_object(context, view_state, static_cast<engine::GameObject*>(first_cloud));
            if (shared_with_first_retained) {
                engine::release_global_textures(CLOUD_TEXTURE_FIRST_SLOT, CLOUD_TEXTURE_COUNT);
            }
        }
        if (second_cloud != nullptr) {
            context->insert_marker("clouds2");
            place_cloud_object(static_cast<engine::GameObject*>(second_cloud), transform);
            render_cloud_object(context, view_state, static_cast<engine::GameObject*>(second_cloud));
        }
    }
    context->set_depth_range(0.0f, 1.0f);
}

bool Main::play_is_running() {
    return Play::instance() != nullptr && application_state() == ApplicationState::play;
}

engine::Vector3<float> Main::view_direction(double yaw, double pitch) {
    engine::Vector3<double> direction;
    direction_from_yaw_and_pitch(&direction, yaw, pitch);
    return engine::narrowed(direction);
}

void Main::handle_telemetry_message(TelemetryWindowMessage* message) {
    if (std::atomic_ref{message->cancelled}.load(std::memory_order_acquire)) {
        return;
    }
    std::atomic_ref{message->processing}.store(true,std::memory_order_release);
    switch (message->command) {
    case TelemetryCommand::open_park: {
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        auto const path = message->path;
        auto const paused = message->boolean_argument;
        message->result = TelemetryResult::handled;
        message->complete();
        open_park(path, paused);
        return;
    }
    case TelemetryCommand::close_park:
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        if (Park::instance() == nullptr) {
            return message->finish(TelemetryResult::no_park);
        }
        message->result = TelemetryResult::handled;
        message->complete();
        return close_park();
    case TelemetryCommand::quit:
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        message->result = TelemetryResult::handled;
        message->complete();
        return engine::Renderer::instance()->quit(0);
    case TelemetryCommand::set_paused:
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        if (!play_is_running()) {
            return message->finish(TelemetryResult::not_playing);
        }
        Play::instance()->set_paused(message->boolean_argument);
        return message->finish(TelemetryResult::handled);
    case TelemetryCommand::set_attraction_mode: {
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        auto const enabled = message->boolean_argument;
        attraction_mode() = enabled;
        if (enabled) {
            hide_status_window();
        }
        engine::log_notice("Set attraction mode: %s\n", attraction_mode() ? "on" : "off");
        return message->finish(TelemetryResult::handled);
    }
    case TelemetryCommand::reenter_play:
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        if (Park::instance() == nullptr) {
            return message->finish(TelemetryResult::no_park);
        }
        if (!play_is_running()) {
            return message->finish(TelemetryResult::not_playing);
        }
        message->result = TelemetryResult::handled;
        message->complete();
        return reenter_play(message->boolean_argument);
    case TelemetryCommand::select_ride: {
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        if (!play_is_running()) {
            return message->finish(TelemetryResult::not_playing);
        }
        auto const selected = Play::instance()->select_ride(message->seat[0], message->seat[1], message->seat[2], message->seat[3]);
        if (auto* views = play_views_instance(); views != nullptr) {
            if (!views->is_ride_view() && views->can_enter_ride_view()) {
                views->switch_to_ride_view(1);
            }
        }
        return message->finish(selected ? TelemetryResult::handled : TelemetryResult::ride_unavailable);
    }
    case TelemetryCommand::reset_head_mounted_view:
        if (!head_mounted_mode()) {
            return message->finish(TelemetryResult::head_mounted_unavailable);
        }
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        reset_head_mounted_view();
        return message->finish(TelemetryResult::handled);
    case TelemetryCommand::place_camera: {
        if (engine::nested_event_loop_depth >= 1) {
            return message->finish(TelemetryResult::busy);
        }
        if (!play_is_running()) {
            return message->finish(TelemetryResult::not_playing);
        }
        auto const position = message->camera_position;
        if (auto* views = play_views_instance(); views != nullptr) {
            auto const yaw = message->camera_yaw;
            auto const pitch = message->camera_pitch;
            if (message->camera_walks) {
                if (!views->is_walk_view()) {
                    views->switch_to_walk_view(nullptr, 1);
                }
            } else if (!views->is_fly_view()) {
                views->switch_to_fly_view(nullptr, 1);
            }
            auto const direction = view_direction(yaw, pitch);
            auto const up = view_direction(yaw, pitch + engine::radians(90.0f));
            play_views_instance()->place_camera(&position, &direction, &up);
        }
        return message->finish(TelemetryResult::handled);
    }
    }
    message->finish(TelemetryResult::unknown_command);
}

std::unique_ptr<VideoExportInterface> Main::create_video_export_encoder_standard(FrameFormat type, float jpeg_quality) {
    return std::make_unique<AviVideoExport>(type, jpeg_quality);
}

std::unique_ptr<VideoExportInterface> Main::create_video_export_encoder_alternate(FrameFormat type, float jpeg_quality) {
    return std::make_unique<MovVideoExport>(type, jpeg_quality);
}
}
