#pragma once

#include "engine/flags.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/light_environment_valid_bit.hpp"
#include "engine/matrix.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/vector.hpp"
#include "engine/view_pass_key.hpp"
#include "engine/water_render_helper.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace engine {
struct Event;
struct JobState;
struct RenderQueueSlot;
struct LightEntity;
struct LightRenderLists;
struct MainView;
struct Mutex;
struct RendererContext;
struct Semaphore;
struct ShadowLightCandidate;
struct SpinLock;
struct StereoViewSetup;
struct TransparentEntry;
struct TransparentQueue;
struct ViewState;

struct DirectionalLightEntry {
    LightEntity* light = nullptr;
    float fade = 0;
};

struct RenderQueueCommand {
    std::uint8_t type = 0;
    std::uint8_t argument = 0;
};

enum class LightEnvironmentChange : std::uint8_t {
    position = 0x1,
    secondary_color = 0x2,
    color = 0x4,
    enabled = 0x8,
    disabled = 0x10,
};
}

template <>
inline constexpr bool is_flag_enum<engine::LightEnvironmentChange> = true;

namespace engine {
struct LightEnvironmentFlags {
    LightEnvironmentChange changed{};
    LightEnvironmentValidBit valid{};
};

void render_view(RendererContext* context, ViewState* view_state, MainView* view, StereoViewSetup const* setup, bool final_pass);
void collect_directional_lights();
void set_light_environment(DirectionalLightEntry const* first, DirectionalLightEntry const* last);
void render_sun_shadow_maps(RendererContext* context, std::int32_t pass_count, MainView* view, ViewState* view_state);
void render_spot_shadow_maps(RendererContext* context, std::int32_t count, ShadowLightCandidate* candidates, ViewState* view_state, MainView* view);
void render_view_scene(RendererContext* context, ViewState* view_state, bool clips_on_all_sides);
void submit_render_queue();
void submit_render_queue_if_idle();
void push_render_queue_command(RenderQueueCommand command);
void wait_render_queue();
void update_view_shadow_matrices(Matrix4x3rm<float> const* camera);
float light_cutoff_distance(float radius, float luminance, float factor);
float light_distance_fade(float radius, float luminance, float distance_squared, float inner_factor, float outer_factor);

inline std::array<void*, 2> current_render_objects{};
Vector4<float>& mutable_camera_offset();
inline ViewPassKey current_pass_key;
inline std::int32_t render_state_cache_count = 0;
inline std::int32_t registered_bit_set_count = 0;
inline bool spot_light_shadows_active = false;
std::int32_t& mutable_render_view_counter();
std::array<Matrix4x4<float>, 3>& shadow_world_matrices();
std::vector<DirectionalLightEntry>& directional_light_entries();
std::deque<RenderQueueCommand>& render_queue_commands();
std::atomic<std::int32_t>& render_queue_pending();
inline std::uint64_t render_queue_queued_count = 0;
std::unique_ptr<WaterRenderHelper>& water_render_helper();
LightEnvironmentFlags& light_environment_flag_bytes();
std::array<std::int32_t, 4> const& spot_shadow_map_sizes();
std::array<TransparentQueue, 3>& transparent_queues();
std::vector<TransparentEntry>& pending_render_queue_entries();
std::array<RenderQueueSlot, 5>& render_queue_slots();
SpinLock& render_queue_lock();
Semaphore& render_queue_semaphore();
Event& render_queue_finished_event();
SpinLock& occluders_lock();
SpinLock& occlusion_test_boxes_lock();
LightRenderLists& light_render_lists();
std::array<Mutex, 8>& entity_extra_data_mutexes();
SpinLock& debug_variable_lock();
Semaphore& sound_frame_semaphore();
std::array<ViewState, 2>& eye_view_states();

WaterRenderHelper* current_water_render_helper();

Vector3<float> window_position_in_target(gui::Size const* target_size, gui::Rect const* viewport, Vector3<float> const* window);
void flush_render_queue(RendererContext* context);
void flush_render_queue_layers(RendererContext* context);
void render_queue_flush_range(RendererContext* context, std::int32_t queue, std::int32_t reserved, std::int32_t clear_after);
std::uint32_t deferred_render_items_pending();
bool transparent_render_items_pending();
void prepare_render_queue();
}
