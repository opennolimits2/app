#include "engine/render_view.hpp"

#include "engine/allege.hpp"
#include "engine/color.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/engine.hpp"
#include "engine/engine_option.hpp"
#include "engine/event.hpp"
#include "engine/fog.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/light.hpp"
#include "engine/light_bounding_object.hpp"
#include "engine/light_game_object.hpp"
#include "engine/light_group.hpp"
#include "engine/light_render_lists.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/main_view.hpp"
#include "engine/matrix_state.hpp"
#include "engine/memory_pool.hpp"
#include "engine/mutex.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/octree.hpp"
#include "engine/parallel.hpp"
#include "engine/parallel_options.hpp"
#include "engine/perspective_shadow_map_manager.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_layer_filter.hpp"
#include "engine/render_queue_slot.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/scene_matrix_state.hpp"
#include "engine/semaphore.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/shadow_receiver_collector.hpp"
#include "engine/spin_lock.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/transparent_entry.hpp"
#include "engine/transparent_queue.hpp"
#include "engine/view_state.hpp"
#include "engine/water_render_helper.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace engine {
namespace {
std::int32_t render_queue_slot_index = 0;
constexpr std::int32_t ENGINE_SEMAPHORE_MAXIMUM = 1000;

constexpr std::int32_t SHADOW_CANDIDATE_CAPACITY = 16;
constexpr std::uint8_t SPOT_SHADOW_QUALITY_COUNT = 4;
constexpr std::int32_t RENDER_QUEUE_SLOT_COUNT = 4;
constexpr std::size_t IMMEDIATE_RENDER_QUEUE_SLOT = 4;
constexpr std::int32_t RENDER_QUEUE_SPIN_LIMIT = 999;
constexpr std::uint8_t render_queue_submit_command = 1;
constexpr std::uint8_t render_queue_finish_command = 2;
constexpr std::uint8_t TRANSPARENT_QUEUE_COUNT = 3;
constexpr std::uint8_t first_prepare_command = 3;
constexpr std::uint8_t second_prepare_command = 4;
constexpr std::uint8_t third_prepare_command = 5;

using ShadowCandidates = std::array<ShadowLightCandidate, SHADOW_CANDIDATE_CAPACITY>;

bool has_color(Vector3<float> const& color) {
    return color.x != 0 || color.y != 0 || color.z != 0;
}

void insert_shadow_candidate(ShadowCandidates& candidates, std::int32_t& count, std::int32_t& limit, std::int32_t effective_limit, LightEntity* light,
                             float distance_squared, float priority_distance_squared, bool final_pass) {
    if (count >= 1) {
        auto const last_index = effective_limit - 1;
        for (std::int32_t index = 0; index < count; ++index) {
            if (!(candidates[index].priority_distance_squared > priority_distance_squared)) {
                continue;
            }
            if (final_pass && count == effective_limit) {
                candidates[effective_limit - 1].light->shadow_fade = 1.0f;
            }
            auto const shift_end = last_index < count ? last_index : count;
            for (auto position = shift_end; position > index; --position) {
                candidates[position] = candidates[position - 1];
            }
            candidates[index].light = light;
            candidates[index].distance_squared = distance_squared;
            candidates[index].priority_distance_squared = priority_distance_squared;
            count = count < effective_limit ? count + 1 : count;
            limit = effective_limit;
            return;
        }
    }
    if (count < effective_limit) {
        candidates[count] = {.light = light, .distance_squared = distance_squared, .priority_distance_squared = priority_distance_squared};
        ++count;
        limit = effective_limit;
        return;
    }
    if (final_pass) {
        light->shadow_fade = 1.0f;
    }
    limit = effective_limit;
}

std::int32_t spot_shadow_limit(std::int32_t limit, std::int32_t count) {
    if (limit <= count) {
        return limit;
    }
    auto* const manager = PerspectiveShadowMapManager::instance();
    if (manager == nullptr) {
        return 0;
    }
    auto const available = manager->spot_shadow_count;
    if (available > count) {
        return limit;
    }
    auto const quality_index = static_cast<std::uint32_t>(shadow_quality_value()) - 1;
    if (quality_index >= SPOT_SHADOW_QUALITY_COUNT) {
        return available;
    }
    auto const size = spot_shadow_map_sizes()[static_cast<std::int8_t>(quality_index)];
    if (manager->resize_spot_shadow_maps(size, available / 6 + 1, false)) {
        return limit;
    }
    return manager->spot_shadow_count;
}

void compute_spot_shadow_matrices(ViewState const& view_state, bool zero_to_one_depth) {
    for (auto const& light : light_entity_lists()[0]) {
        if (!light->directional || light->type != LightType::spot) {
            continue;
        }
        if (!light->volume_enabled && light->cookie_texture == nullptr) {
            continue;
        }
        if (!has_color(light->color)) {
            continue;
        }
        bool intersection = false;
        if (!light->bounding_object.intersects_frustum(&view_state.frustum, &intersection)) {
            continue;
        }
        Matrix4x4<float> projection;
        multiply_matrix4x4_dispatched(light->projection, light->view, projection);
        if (zero_to_one_depth) {
            for (auto& column : projection.columns) {
                column.z = (column.z + column.w) * 0.5f;
            }
        }
        Matrix4x4<float> bias;
        texture_bias_matrix(bias, 0.0f, 0, 0);
        Matrix4x4<float> biased;
        multiply_matrix4x4_dispatched(bias, projection, biased);
        projection = biased;
        light->shadow_texture_matrix = projection;
    }
}

void prepare_point_or_spot_light(LightEntity* light, LightType type) {
    auto const scale = light_intensity_scale();
    light->scaled_color = {.x = light->color.x * scale, .y = light->color.y * scale, .z = scale * light->color.z};
    auto const radius = light->radius;
    auto cone = 0.0f;
    if (type == LightType::spot) {
        cone = light->cone;
    }
    auto const radius_squared = radius * radius;
    light->attenuation = {
        .x = 1.0f / 15.0f,
        .y = 1.0f / radius_squared,
        .z = 15.0f / radius_squared,
        .w = cone,
    };
}

float squared_distance_to_camera(Vector3<float> const& position) {
    auto const camera = camera_offset();
    auto const delta_x = position.x - camera.x;
    auto const delta_y = position.y - camera.y;
    auto const square_x = delta_x * delta_x;
    auto const square_y = delta_y * delta_y;
    auto const planar = square_x + square_y;
    auto const delta_z = position.z - camera.z;
    auto const square_z = delta_z * delta_z;
    return planar + square_z;
}

Vector3<float> spot_light_center(LightEntity const* light) {
    auto const half_height = light->size.z * 0.5f;
    auto const center_z = half_height + light->direction.z;
    auto const half_width = light->size.x * 0.5f;
    auto const half_depth = light->size.y * 0.5f;
    return {.x = light->direction.x + half_width, .y = light->direction.y + half_depth, .z = center_z};
}

void classify_lights(ViewState* view_state, ShadowCandidates& candidates, std::int32_t& count, std::int32_t& limit, bool final_pass) {
    auto& rendered = light_render_lists().lists[0];
    for (auto const& entry : light_entity_lists()[1]) {
        auto* const light = entry.get();
        light->shadow_slot = -1;
        if (!light->directional) {
            continue;
        }
        auto const type = light->type;
        if (type != LightType::point && type != LightType::spot) {
            if (type != LightType::directional) {
                continue;
            }
            light->shadow_receivers_collected = true;
            light->fade = 1.0f;
            rendered.emplace_back(light);
            light->scaled_color = light->color;
            light->attenuation = {};
            continue;
        }
        if (!has_color(light->color)) {
            continue;
        }
        rendered.emplace_back(light);
        prepare_point_or_spot_light(light, type);
        bool intersection = false;
        if (!light->bounding_object.intersects_frustum(&view_state->frustum, &intersection)) {
            continue;
        }
        auto const distance_squared = squared_distance_to_camera(light->direction);
        auto priority_distance_squared = distance_squared;
        if (type == LightType::spot) {
            priority_distance_squared = squared_distance_to_camera(spot_light_center(light));
        }
        auto const shadow_candidate = spot_light_shadows_active && type == LightType::spot && light->casts_shadows;
        if (has_flag(view_state->flags, ViewStateFlag::orthographic)) {
            if (!shadow_candidate) {
                light->shadow_receivers_collected = true;
                light->fade = 1.0f;
                continue;
            }
            insert_shadow_candidate(candidates, count, limit, spot_shadow_limit(limit, count), light, distance_squared, priority_distance_squared, final_pass);
            continue;
        }
        auto const cutoff = light_cutoff_distance(light->radius, color_luminance({light->color.x, light->color.y, light->color.z}, LuminanceWeights::rec601), 6.0f);
        if (!(distance_squared < cutoff * cutoff)) {
            continue;
        }
        if (!shadow_candidate) {
            light->shadow_receivers_collected = true;
            light->fade = light_distance_fade(light->radius, color_luminance({light->color.x, light->color.y, light->color.z}, LuminanceWeights::rec601), distance_squared, 5.0f, 6.0f);
            continue;
        }
        insert_shadow_candidate(candidates, count, limit, spot_shadow_limit(limit, count), light, distance_squared, priority_distance_squared, final_pass);
    }
}

void collect_shadow_receivers(ViewState* view_state, ShadowCandidates& candidates, std::int32_t count) {
    auto const saved_in_render = in_render;
    in_render = false;
    if (count != 0) {
        ParallelOptions const options = {.thread_count = engine_thread_count, .priority = parallel_priority()};
        ShadowReceiverCollector const collector = {.view = view_state, .candidates = candidates.data()};
        ParallelIndexBody const body = [collector](std::int32_t index) { collector.collect(index); };
        options.parallel_for_each(0, count, body);
    }
    in_render = saved_in_render;
}

void update_light_projectors() {
    for (auto* const light : light_render_lists().lists[0]) {
        if (!light->shadow_receivers_collected) {
            continue;
        }
        auto* const owner = light->owner_light_game_object;
        if (owner == nullptr || !light->projector_dirty) {
            continue;
        }
        auto* const object = owner;
        light->projector_dirty = false;
        if (object->query_octree() == nullptr) {
            continue;
        }
        auto* const projected_light = owner->light.get();
        AxisAlignedBoundingBox box;
        if (!projected_light->bounding_object.get_bounds(&box)) {
            continue;
        }
        object->flags = (object->flags & ~bounds_state_flags) | GameObjectFlag::renderable | GameObjectFlag::world_changed;
        object->local_bounding_box = {
            .center = box.center,
            .half_extents = box.half_extents,
            .axes = {{{.x = 1, .y = 0, .z = 0}, {.x = 0, .y = 1, .z = 0}, {.x = 0, .y = 0, .z = 1}}},
        };
        object->update_hierarchy(false, false, 0);
    }
}

}

namespace {

void render_water_passes(RendererContext* context, ViewState* eye_state, StereoViewSetup const* setup, bool first_eye, bool final_pass) {
    if (!RenderOptions::instance().water_rendering && !RenderOptions::instance().water_reflection) {
        return;
    }
    auto* const helper = water_render_helper().get();
    if (helper == nullptr || (!helper->refraction_enabled && !helper->reflection_enabled)) {
        return;
    }
    if (!helper->view_visible(eye_state)) {
        return;
    }
    auto pass_setup = *setup;
    pass_setup.sample_index = 0xff;
    pass_setup.sample_identifier = 0;
    if (RenderOptions::instance().water_reflection && water_render_helper()->reflection_enabled) {
        water_render_helper()->begin_reflection(eye_state, first_eye);
        eye_state->pass_type = ViewPassType::water_reflection;
        auto* const reflection_view = water_render_helper()->reflection_view.get();
        ++mutable_render_view_counter();
        eye_state->store_level_of_detail();
        renderer_listener()->render_eye_view(context, eye_state, &pass_setup, reflection_view, &light_render_lists(), first_eye, final_pass);
        water_render_helper()->end_reflection();
    }
    if (RenderOptions::instance().water_rendering && water_render_helper()->refraction_enabled) {
        water_render_helper()->begin_refraction(context, eye_state, first_eye);
        eye_state->pass_type = ViewPassType::water_refraction;
        auto* const refraction_view = water_render_helper()->refraction_view.get();
        ++mutable_render_view_counter();
        eye_state->store_level_of_detail();
        renderer_listener()->render_eye_view(context, eye_state, &pass_setup, refraction_view, &light_render_lists(), first_eye, final_pass);
        water_render_helper()->end_refraction(context, eye_state);
    }
    water_render_helper()->finish_views(eye_state);
}

void render_eyes(RendererContext* context, ViewState* view_state, MainView* view, StereoViewSetup const* setup, bool final_pass) {
    auto& states = eye_view_states();
    auto const eye_count = setup->stereo ? 2 : 1;
    for (std::int32_t eye = 0; eye != eye_count; ++eye) {
        auto* const eye_state = &states[static_cast<std::size_t>(eye)];
        eye_state->eye_index = static_cast<std::uint8_t>(eye);
        SceneMatrixState::instance().store_previous_view_projection(*eye_state, view_state, view, static_cast<std::size_t>(eye));
        if (setup->stereo) {
Renderer::set_current_matrices(&eye_state->projection, &eye_state->view,
                                 has_flag(eye_state->flags, ViewStateFlag::similarity) ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
        }
        Matrix4x3rm<float> camera;
        eye_state->view.invert_similarity_into(camera);
        update_view_shadow_matrices(&camera);
        auto const first_eye = eye == 0;
        render_water_passes(context, eye_state, setup, first_eye, final_pass);
        eye_state->pass_type = ViewPassType::main;
        ++mutable_render_view_counter();
        eye_state->store_level_of_detail();
        renderer_listener()->render_eye_view(context, eye_state, setup, view, &light_render_lists(), first_eye, final_pass);
        if (has_flag(eye_state->flags, ViewStateFlag::without_present)) {
            continue;
        }
        auto const mode = setup->stereo ? setup->eye_frustums[static_cast<std::size_t>(eye)].display_eye : MirrorMode::fit;
        context->present_to_head_mounted_display(view->postfx_frame_buffers[view->postfx_current_index].get(), mode, eye, eye_count,
                                                 eye_state->viewport);
    }
}

void release_rendered_lights() {
    for (auto* const light : light_render_lists().lists[0]) {
        if (!light->shadow_receivers_collected) {
            continue;
        }
        light->shadow_receivers_collected = false;
        light->shadow_receivers.clear();
    }
}
}

void push_render_queue_command(RenderQueueCommand command) {
    auto& lock = render_queue_lock();
    lock.lock();
    render_queue_commands().push_back(command);
    lock.unlock();
    render_queue_pending().fetch_add(1);
    render_queue_semaphore().post();
}

namespace {
void submit_render_queue_slot(std::size_t index) {
    auto& slot = render_queue_slots()[index];
    ASSERT(slot.entries.empty());
    std::atomic_ref{slot.in_flight}.store(true, std::memory_order_release);
    slot.entries.swap(pending_render_queue_entries());
    push_render_queue_command({.type = render_queue_submit_command, .argument = static_cast<std::uint8_t>(index)});
    render_queue_queued_count = 0;
}

bool render_queue_slot_busy(std::size_t index) {
    return std::atomic_ref{render_queue_slots()[index].in_flight}.load(std::memory_order_acquire);
}
}

void submit_render_queue() {
    auto const& in_flight = pending_render_queue_entries();
    if (in_flight.empty()) {
        return;
    }
    auto index = render_queue_slot_index;
    if (render_queue_slot_busy(static_cast<std::size_t>(index))) {
        for (std::int32_t spins = 0;; ++spins) {
            if (!render_queue_slot_busy(IMMEDIATE_RENDER_QUEUE_SLOT)) {
                submit_render_queue_slot(IMMEDIATE_RENDER_QUEUE_SLOT);
                return;
            }
            index = render_queue_slot_index;
            if (spins >= RENDER_QUEUE_SPIN_LIMIT) {
                wait_render_queue();
            }
            if (!render_queue_slot_busy(static_cast<std::size_t>(index))) {
                break;
            }
        }
    }
    submit_render_queue_slot(static_cast<std::size_t>(index));
    render_queue_slot_index = index + 1 == RENDER_QUEUE_SLOT_COUNT ? 0 : index + 1;
}

void submit_render_queue_if_idle() {
    auto const index = render_queue_slot_index;
    if (render_queue_slot_busy(static_cast<std::size_t>(index))) {
        return;
    }
    submit_render_queue_slot(static_cast<std::size_t>(index));
    render_queue_slot_index = index + 1 == RENDER_QUEUE_SLOT_COUNT ? 0 : index + 1;
}

void wait_render_queue() {
    if (render_queue_pending().load(std::memory_order_acquire) != 0) {
        push_render_queue_command({.type = render_queue_finish_command, .argument = 0});
        render_queue_finished_event().wait();
    }
    render_queue_slot_index = 0;
}

void update_view_shadow_matrices(Matrix4x3rm<float> const* camera) {
    Matrix4x4<float> camera_matrix;
    convert_to_matrix4x4(*camera, camera_matrix);
    auto const& world = shadow_world_matrices();
    auto& state = mutable_shadow_matrices_state();
    for (std::size_t index = 0; index < world.size(); ++index) {
        Matrix4x4<float> product;
        multiply_matrix4x4_dispatched(world[index], camera_matrix, product);
        auto const& columns = product.columns;
        state[index * 4 + 0] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
        state[index * 4 + 1] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
        state[index * 4 + 2] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
        state[index * 4 + 3] = {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w};
    }
    renderer_state_bits() |= RendererStateBit::shadow_matrices;
}

float light_cutoff_distance(float radius, float luminance, float factor) {
    return std::sqrt(std::max(luminance, 1.0f)) * radius * factor;
}

float light_distance_fade(float radius, float luminance, float distance_squared, float inner_factor, float outer_factor) {
    auto const scaled = std::sqrt(std::max(luminance, 1.0f)) * radius;
    auto const inner = scaled * inner_factor;
    if (!(inner * inner < distance_squared)) {
        return 1.0f;
    }
    auto const outer = scaled * outer_factor;
    auto const covered = std::sqrt(distance_squared) - inner;
    auto const range = outer - inner;
    return std::max(1.0f - covered / range, 0.0f);
}

void set_light_environment(DirectionalLightEntry const* first, DirectionalLightEntry const* last) {
    auto& vectors = light_environment_vectors();
    auto& flags = light_environment_flag_bytes();
    std::int32_t count = 0;
    if (first != last) {
        ASSERT(MatrixState::current() == &SceneMatrixState::instance().matrices);
        auto request = MatrixStateBit::model_view | MatrixStateBit::inverse_model_view;
        update_matrix_state(request);
        for (auto const* entry = first; entry != last; ++entry) {
            auto* const light = entry->light;
            if (light->type != LightType::directional || count > 0) {
                continue;
            }
            Vector4<float> const origin = {.x = 0, .y = 0, .z = 0, .w = 1};
            vectors = {origin, origin, origin, origin};
            flags = {.changed = {}, .valid = LightEnvironmentValidBit::position};
            Vector4<float> const direction = {.x = light->direction.x, .y = light->direction.y, .z = light->direction.z, .w = light->direction_w};
            vectors[0] = SceneMatrixState::instance().matrices.model_view * direction;
            vectors[1] = direction;
            auto const previous_changed = flags.changed;
            auto changed = previous_changed | LightEnvironmentChange::position;
            flags.changed = changed;
            Vector4<float> const secondary = {.x = light->secondary_color.x, .y = light->secondary_color.y, .z = light->secondary_color.z, .w = 0};
            auto valid = flags.valid;
            auto const& stored_secondary = vectors[2];
            if (stored_secondary.x != secondary.x || stored_secondary.y != secondary.y || stored_secondary.z != secondary.z ||
                stored_secondary.w != secondary.w || !has_flag(valid, LightEnvironmentValidBit::secondary_color)) {
                valid |= LightEnvironmentValidBit::secondary_color;
                flags.valid = valid;
                changed = previous_changed | LightEnvironmentChange::position | LightEnvironmentChange::secondary_color;
                flags.changed = changed;
                vectors[2] = secondary;
            }
            Vector4<float> const color = {.x = light->color.x, .y = light->color.y, .z = light->color.z, .w = 0};
            auto const& stored_color = vectors[3];
            if (stored_color.x != color.x || stored_color.y != color.y || stored_color.z != color.z || stored_color.w != color.w ||
                !has_flag(valid, LightEnvironmentValidBit::color)) {
                valid |= LightEnvironmentValidBit::color;
                flags.valid = valid;
                changed = changed | LightEnvironmentChange::color;
                flags.changed = changed;
                vectors[3] = color;
            }
            if (!has_flag(valid, LightEnvironmentValidBit::enabled)) {
                flags.valid = valid | LightEnvironmentValidBit::enabled;
                flags.changed = changed | LightEnvironmentChange::enabled;
            }
            count = 1;
        }
    }
    auto changed = flags.changed;
    if (count <= 0 && has_flag(flags.valid, LightEnvironmentValidBit::enabled)) {
        auto const disabled = changed | LightEnvironmentChange::disabled;
        flags.changed = disabled;
        flags.valid &= ~LightEnvironmentValidBit::enabled;
        auto const& color = vectors[3];
        if (color.x != 0 || color.y != 0 || color.z != 0 || color.w != 0) {
            changed = changed | LightEnvironmentChange::disabled | LightEnvironmentChange::color;
            flags.changed = changed;
            vectors[3] = {};
        } else {
            changed = disabled;
        }
        auto const& secondary = vectors[2];
        if (secondary.x != 0 || secondary.y != 0 || secondary.z != 0 || secondary.w != 0) {
            changed = changed | LightEnvironmentChange::secondary_color;
            flags.changed = changed;
            vectors[2] = {};
        }
        active_light_counts[0] = count;
    } else {
        active_light_counts[0] = count;
        if (changed == LightEnvironmentChange{}) {
            return;
        }
    }
    if (has_flag(changed, LightEnvironmentChange::color)) {
        scaled_sky_color_gain().w = -1.0f;
    }
    if (has_flag(changed, LightEnvironmentChange::secondary_color)) {
        scaled_sky_color_base().w = -1.0f;
    }
}

void collect_directional_lights() {
    auto& entries = directional_light_entries();
    auto* cursor = entries.data();
    for (auto const& light : light_entity_lists()[1]) {
        if (light->type != LightType::directional || !light->directional) {
            continue;
        }
        if (cursor != entries.data() + entries.size()) {
            cursor->light = light.get();
            cursor->fade = light->fade;
            ++cursor;
            continue;
        }
        entries.emplace_back(DirectionalLightEntry{.light = light.get(), .fade = light->fade});
        cursor = entries.data() + entries.size();
    }
    set_light_environment(entries.data(), cursor);
}

void render_sun_shadow_maps(RendererContext* context, std::int32_t pass_count, MainView* view, ViewState* view_state) {
    if (pass_count == 0) {
        return;
    }
    PerspectiveShadowMapManager::instance()->begin_sun_shadow_passes(context);
    for (std::int32_t pass = 0; pass < pass_count; ++pass) {
        ViewState* pass_view = nullptr;
        auto const* const casters = PerspectiveShadowMapManager::instance()->prepare_sun_shadow_pass(context, pass, &pass_view);
        if (casters == nullptr) {
            continue;
        }
        ++mutable_render_view_counter();
        pass_view->store_level_of_detail();
        auto const saved_pass_key = current_pass_key;
        current_pass_key = pass_view->pass_key;
        view->begin_render(&pass_view->viewport);
        render_target_attachment_bits &= ~RenderTargetAttachmentBit::sun_shadows;
        std::uint32_t const all_layers = 0xffffffff;
        RenderLayerFilter::instance().set(&all_layers, false);
        disable_fog();
        for (auto const& caster : *casters) {
            const_cast<GameObject*>(caster.object)->render(pass_view, caster.level_of_detail);
        }
        flush_render_queue(context);
        renderer_listener()->on_scene_event(context, pass_view);
        view->end_render();
        current_pass_key = saved_pass_key;
        PerspectiveShadowMapManager::instance()->finish_sun_shadow_pass(context, pass);
    }
    PerspectiveShadowMapManager::instance()->end_sun_shadow_passes(context, view_state, false);
}

void render_view(RendererContext* context, ViewState* view_state, MainView* view, StereoViewSetup const* setup, bool final_pass) {
    ASSERT(!in_render);
    auto const zero_to_one_depth = depth_range_zero_to_one();
    view->begin_render(&view_state->viewport);
    if (auto* const manager = PerspectiveShadowMapManager::instance(); manager != nullptr) {
        manager->select_gpu(shadow_gpu_index);
    }
    auto const original_flags = view_state->flags;
    auto flags = original_flags;
    if (setup->head_view_active) {
        std::uint8_t const properties = setup->head_view_properties;
        view_state->set_view(setup->head_view, properties);
        flags = view_state->flags;
    }
    current_render_objects = {};
    auto& camera = mutable_camera_offset();
    camera.x = view_state->camera_position.x;
    camera.y = view_state->camera_position.y;
    camera.z = view_state->camera_position.z;
    renderer_state_bits() |= RendererStateBit::view_world_position;
    current_pass_key = view_state->pass_key;
    render_state_cache_count = 0;
    registered_bit_set_count = 0;
    Renderer::set_current_matrices(&view_state->projection, &view_state->view,
                         has_flag(flags, ViewStateFlag::similarity) ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    renderer_listener()->prepare_render_view(context, view_state, view);
    auto& states = eye_view_states();
    states[0].assign(*view_state);
    if (setup->stereo) {
        states[1].assign(*view_state);
        std::uint8_t const properties = has_flag(original_flags, ViewStateFlag::similarity) ? 1 : 0;
        states[0].set_perspective(setup->eye_frustums[0].tangents, setup->eye_frustums[0].tangents, view_state->near, view_state->far);
        states[0].set_view(setup->eye_views[0], properties);
        states[1].set_perspective(setup->eye_frustums[1].tangents, setup->eye_frustums[1].tangents, view_state->near, view_state->far);
        states[1].set_view(setup->eye_views[1], properties);
    }
    renderer_listener()->start_occlusion_views(context, &states[0], view, true);
    auto const spot_shadows = PerspectiveShadowMapManager::instance() != nullptr && spot_light_shadows_option;
    auto candidate_limit = spot_shadows ? SHADOW_CANDIDATE_CAPACITY : 0;
    spot_light_shadows_active = spot_shadows;
    set_depth_range(has_flag(view_state->flags, ViewStateFlag::orthographic), view_state->near, view_state->far);
    std::int32_t sun_shadow_passes = 0;
    in_render = true;
    if (PerspectiveShadowMapManager::instance() != nullptr && shadows_available_option) {
        view_state->pass_type = ViewPassType::shadow;
        auto const layers = view_state->render_layer_mask;
        view_state->render_layer_mask = static_cast<std::uint32_t>(renderer_listener()->filter_message(layers));
        sun_shadow_passes = PerspectiveShadowMapManager::instance()->request_compute(view_state, setup->stereo);
        view_state->render_layer_mask = layers;
    }
    compute_spot_shadow_matrices(*view_state, zero_to_one_depth);
    light_render_lists().clear();
    ShadowCandidates candidates;
    std::int32_t candidate_count = 0;
    classify_lights(view_state, candidates, candidate_count, candidate_limit, final_pass);
    collect_directional_lights();
    collect_shadow_receivers(view_state, candidates, candidate_count);
    if (setup->stereo) {
        renderer_listener()->start_occlusion_views(context, &states[1], view, false);
    }
    render_sun_shadow_maps(context, sun_shadow_passes, view, view_state);
    if (candidate_count != 0) {
        render_spot_shadow_maps(context, candidate_count, candidates.data(), view_state, view);
    }
    submit_render_queue();
    wait_render_queue();
    update_light_projectors();
    render_eyes(context, view_state, view, setup, final_pass);
    current_render_objects = {};
    in_render = false;
    submit_render_queue();
    wait_render_queue();
    release_rendered_lights();
    renderer_listener()->finish_occlusion_views();
    view->end_render();
}

WaterRenderHelper* current_water_render_helper() {
    return water_render_helper().get();
}

OccluderRegistryAccess access_occluders() {
    occluders_lock().lock();
    return {.occluders = &registered_occluders(), .submitted_polygon_count = 0, .drawn_polygon_count = 0};
}

void release_occluders(OccluderRegistryAccess* access) {
    if (access->occluders == nullptr) {
        return;
    }
    auto& totals = occluder_polygon_totals;
    totals[0] = totals[0] + access->submitted_polygon_count;
    totals[1] = totals[1] + access->drawn_polygon_count;
    occluders_lock().unlock();
}

void lock_occlusion_test_boxes() {
    occlusion_test_boxes_lock().lock();
}

void unlock_occlusion_test_boxes() {
    occlusion_test_boxes_lock().unlock();
}

std::vector<OcclusionTestBox> const& occlusion_test_boxes() {
    return registered_occlusion_test_boxes();
}

void render_view_scene(RendererContext* context, ViewState* view_state, bool clips_on_all_sides) {
    if (view_state->render_layer_mask != 0) {
        if (view_state->occlusion_state != nullptr) {
            view_state->occlusion_state->render_visible(view_state);
        } else {
            scene_octree()->root->render_objects(view_state, view_state->active_plane_mask);
            if (secondary_octree()->has_objects()) {
                auto const secondary_view = view_state->clipped(!clips_on_all_sides);
                secondary_octree()->root->render_objects(&secondary_view, secondary_view.active_plane_mask);
            }
        }
        flush_pending_shaders(context);
    }
}

std::int32_t& mutable_render_view_counter() {
    static std::int32_t counter = 0;
    return counter;
}

std::int32_t render_view_counter() {
    return mutable_render_view_counter();
}

std::array<Matrix4x4<float>, 3>& shadow_world_matrices() {
    static std::array<Matrix4x4<float>, 3> matrices = {};
    return matrices;
}

std::vector<DirectionalLightEntry>& directional_light_entries() {
    static std::vector<DirectionalLightEntry> entries;
    return entries;
}

std::deque<RenderQueueCommand>& render_queue_commands() {
    static std::deque<RenderQueueCommand> commands;
    return commands;
}

std::atomic<std::int32_t>& render_queue_pending() {
    static std::atomic<std::int32_t> pending = 0;
    return pending;
}

std::unique_ptr<WaterRenderHelper>& water_render_helper() {
    static std::unique_ptr<WaterRenderHelper> helper;
    return helper;
}

std::vector<OccluderInstance>& registered_occluders() {
    static std::vector<OccluderInstance> occluders;
    return occluders;
}

std::vector<OcclusionTestBox>& registered_occlusion_test_boxes() {
    static std::vector<OcclusionTestBox> boxes;
    return boxes;
}

std::array<std::int32_t, 4> const& spot_shadow_map_sizes() {
    static constexpr std::array<std::int32_t, 4> SIZES = {128, 256, 512, 512};
    return SIZES;
}

std::vector<TransparentEntry>& pending_render_queue_entries() {
    static std::vector<TransparentEntry> entries;
    return entries;
}

std::array<RenderQueueSlot, 5>& render_queue_slots() {
    static std::array<RenderQueueSlot, 5> slots;
    return slots;
}

SpinLock& render_queue_lock() {
    static SpinLock lock;
    return lock;
}

SpinLock& occluders_lock() {
    static SpinLock lock;
    return lock;
}

SpinLock& occlusion_test_boxes_lock() {
    static SpinLock lock;
    return lock;
}

SpinLock& debug_variable_lock() {
    static SpinLock lock;
    return lock;
}

Semaphore& render_queue_semaphore() {
    static Semaphore semaphore(ENGINE_SEMAPHORE_MAXIMUM, 0);
    return semaphore;
}

Event& render_queue_finished_event() {
    static Event event;
    return event;
}

Semaphore& sound_frame_semaphore() {
    static Semaphore semaphore(1, 0);
    return semaphore;
}

LightRenderLists& light_render_lists() {
    static LightRenderLists lists;
    return lists;
}

std::array<Mutex, 8>& entity_extra_data_mutexes() {
    static std::array<Mutex, 8> mutexes;
    return mutexes;
}

std::array<ViewState, 2>& eye_view_states() {
    static std::array<ViewState, 2> states;
    return states;
}

std::array<TransparentQueue, 3>& transparent_queues() {
    static std::array<TransparentQueue, 3> queues;
    return queues;
}

void flush_render_queue(RendererContext* context) {
    flush_pending_shaders(context);
}

void flush_render_queue_layers(RendererContext* context) {
    render_transparent_queue(context, 0, 1, 0);
    render_transparent_queue(context, 1, 1, 0);
    render_transparent_queue(context, 2, 1, 0);
    recycle_memory_pool_blocks();
}

void render_queue_flush_range(RendererContext* context, std::int32_t queue, std::int32_t, std::int32_t clear_after) {
    auto const index = static_cast<std::uint8_t>(queue);
    ASSERT(index < TRANSPARENT_QUEUE_COUNT);
    render_transparent_queue(context, index, clear_after, 0);
}

std::uint32_t deferred_render_items_pending() {
    auto const& counts = transparent_queue_item_counts();
    auto const& flags = transparent_queue_has_blended;
    std::uint32_t first = 0;
    if (counts[0] != 0) {
        first = flags[0] != 0 ? 3 : 1;
    }
    std::uint32_t second = 0;
    if (counts[1] != 0) {
        second = flags[1] == 0 ? 4 : 0xc;
    }
    std::uint32_t third = 0;
    if (counts[2] != 0) {
        third = flags[2] == 0 ? 0x10 : 0x30;
    }
    return first | second | third;
}

bool transparent_render_items_pending() {
    return transparent_queue_item_counts()[0] != 0;
}

void prepare_render_queue() {
    submit_render_queue();
    push_render_queue_command({.type = first_prepare_command, .argument = 0});
    push_render_queue_command({.type = second_prepare_command, .argument = 0});
    push_render_queue_command({.type = third_prepare_command, .argument = 0});
}

Vector3<float> window_position_in_target(gui::Size const* target_size, gui::Rect const*, Vector3<float> const* window) {
    if (!texture_origin_upper_left()) {
        return {.x = window->x, .y = window->y, .z = window->z};
    }
    auto const height = static_cast<float>(target_size->height);
    return {.x = window->x, .y = height - window->y, .z = window->z};
}
}
