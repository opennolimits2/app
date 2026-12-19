#include "engine/engine_initialization.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/renderer.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/system.hpp"
#include "engine/time_service.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/rc_sound_layer.hpp"

#include <array>
#include <cstdint>

namespace nolimits {

bool check_for_updates(bool) {
    return false;
}

namespace {
constexpr std::array<TemporalSample, 2> TWO_TEMPORAL_SAMPLE_OFFSETS = {{
    {.offset = {.x = 0.25f, .y = -0.25f}, .identifier = 1},
    {.offset = {.x = -0.25f, .y = 0.25f}, .identifier = 2},
}};
constexpr std::array<TemporalSample, 5> FIVE_TEMPORAL_SAMPLE_OFFSETS = {{
    {.offset = {.x = 0.375f, .y = -0.125f}, .identifier = 3},
    {.offset = {.x = -0.125f, .y = 0.375f}, .identifier = 4},
    {.offset = {.x = 0.125f, .y = -0.375f}, .identifier = 5},
    {.offset = {.x = -0.375f, .y = 0.125f}, .identifier = 6},
    {.offset = {.x = 0.0f, .y = 0.0f}, .identifier = 0},
}};

}

std::array<TemporalSample, 2> const& two_temporal_samples() {
    return TWO_TEMPORAL_SAMPLE_OFFSETS;
}

std::array<TemporalSample, 5> const& five_temporal_samples() {
    return FIVE_TEMPORAL_SAMPLE_OFFSETS;
}

void request_application_quit() {
    engine::Renderer::instance()->quit(0);
}

void play_click_sound() {
    auto* const handle = static_cast<engine::SoundPlayHandle*>(click_sound_handle.get());
    if (handle == nullptr) {
        return;
    }
    auto* const layer = engine::SoundLayer::instance();
    engine::SoundLayer* lock = nullptr;
    layer->stop(lock, handle);
    layer->play(lock, handle, false);
    if (lock != nullptr) {
        lock->unlock();
    }
}

void commit_sound_listener() {
    if (sound_frame_pending) {
        return;
    }
    auto* const sound_layer = RCSoundLayer::instance();
    auto* const views = play_views_instance();
    if (sound_layer == nullptr || views == nullptr) {
        return;
    }
    auto const* time = &engine::engine_time();
    auto const paused = time->paused;
    auto frame_duration = time->frame_duration;
    if (!paused) {
        frame_duration *= static_cast<double>(time->time_factor);
    }
    auto const orientation = views->camera_setup.head_view;
    auto const position = views->camera_setup.head_position;
    sound_layer->commit(Park::instance(), orientation, position, views->camera_velocity, true, false, paused, static_cast<float>(frame_duration));
    sound_frame_pending = true;
}

void limit_frame_scalar(float value) {
    if (!screen_fade_enabled()) {
        return;
    }
    auto const current = screen_fade_level();
    screen_fade_level() = current < value ? current : value;
}

bool& view_profiling_enabled() {
    static bool enabled = false;
    return enabled;
}

bool view_profiling_active() {
    return view_profiling_enabled();
}

}
