#include "nolimits/main_render_view.hpp"

#include "engine/allege.hpp"
#include "engine/ambient_occlusion_helper.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/bounding_volume.hpp"
#include "engine/chromatic_aberration.hpp"
#include "engine/clip_planes.hpp"
#include "engine/coverage_buffer_helper.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/engine_option.hpp"
#include "engine/engine_shutdown.hpp"
#include "engine/entity_parameters.hpp"
#include "engine/exposure.hpp"
#include "engine/fog.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/frustum.hpp"
#include "engine/game_object.hpp"
#include "engine/ground_fog_state.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/hdr_helper.hpp"
#include "engine/light.hpp"
#include "engine/light_render_lists.hpp"
#include "engine/lightweight_semaphore.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/main_view.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/memory_pool.hpp"
#include "engine/occlusion_culling.hpp"
#include "engine/oriented_bounding_box.hpp"
#include "engine/pending_shaders.hpp"
#include "engine/post_effect_flags.hpp"
#include "engine/post_effect_render_states.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_layer_filter.hpp"
#include "engine/render_submission.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/render_targets.hpp"
#include "engine/render_view.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/stereo_view_setup.hpp"
#include "engine/texture.hpp"
#include "engine/view_state.hpp"
#include "nolimits/background.hpp"
#include "nolimits/edit_object_draw_object.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/engine_owned_instance.hpp"
#include "nolimits/engine_owned_part.hpp"
#include "nolimits/environment.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_intern.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_frame.hpp"
#include "nolimits/park_loaded_listener.hpp"
#include "nolimits/park_session.hpp"
#include "nolimits/paths.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_views.hpp"
#include "nolimits/registered_object.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/sky_reference.hpp"
#include "nolimits/software_occlusion_buffer_state.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/user_interface.hpp"
#include "nolimits/weather.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <utility>
#include <vector>

namespace nolimits {
void* draw_tree_edit_objects() {
    return pending_edit_object_draw_head;
}

namespace {
using engine::ClearBuffer;
using engine::RenderTargetClear;
using engine::MainView;
using engine::RendererContext;
using engine::ViewPassType;
using engine::ViewState;
using engine::ViewStateFlag;
using engine::ViewportRectangle;

constexpr std::uint16_t presented_view_flag = 0x10;
constexpr std::uint32_t sky_render_flag = 0x1;
constexpr std::uint32_t precipitation_render_flag = 0x4;
constexpr std::uint32_t overlay_render_flag = 0x8;
constexpr std::uint32_t vignette_render_flag = 0x10;
constexpr std::uint32_t post_process_render_flag = 0x20;
constexpr std::uint32_t chromatic_aberration_render_flag = 0x40;
constexpr std::uint32_t hdr_render_flag = 0x100;
constexpr std::uint32_t ambient_occlusion_render_flag = 0x200;
constexpr std::uint32_t bloom_render_flag = 0x1000;
constexpr std::uint32_t occluder_overlay_disabled_render_flag = 0x2000;
constexpr std::uint32_t temporal_multisampling_render_flag = 0x4000;
constexpr std::uint32_t temporal_antialiasing_render_flag = 0x8000;
constexpr std::uint32_t WATER_RENDER_LAYER = 0x8000;
constexpr std::uint32_t WATER_CLIP_PLANE_INDEX = 6;
constexpr std::int32_t VIEW_INPUT_TEXTURE_SLOT = 0x2f;
constexpr std::int32_t DECAL_TEXTURE_SLOT = 0x30;
constexpr std::int32_t NORMAL_TEXTURE_SLOT = 0x31;
constexpr std::uint32_t PROJECTED_DECAL_PARAMETER_COUNT = 7;
constexpr std::uint32_t DEPTH_LAYERS = 0xfffffffe;
constexpr std::uint32_t ALL_LAYERS = 0xffffffff;
constexpr std::uint32_t NO_LAYERS = 0;
constexpr ClearBuffer CLEAR_DEPTH_AND_STENCIL = ClearBuffer::depth | ClearBuffer::stencil;
constexpr ClearBuffer CLEAR_ALL_BUFFERS = ClearBuffer::color | ClearBuffer::depth | ClearBuffer::stencil;
constexpr auto depth_copy_draw_flags = engine::DynamicVertexFlag::position;
constexpr auto scene_resolve_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;
constexpr std::size_t PLAIN_TONE_MAPPING_SHADER = 4;
constexpr float BACKGROUND_MINIMUM_NEAR = 1.0f;
constexpr float REFLECTION_DEPTH_CLEAR = 0.0f;
constexpr float DEFAULT_DEPTH_CLEAR = 65504.0f;
constexpr float CAMERA_WATER_HEIGHT = 0.23f;
constexpr std::uint16_t POST_PROCESS_EFFECT = 0x400;
constexpr std::size_t PRIMARY_OCCLUSION_VIEW = 0;
constexpr std::size_t REFRACTION_OCCLUSION_VIEW = 1;
constexpr std::size_t REFLECTION_OCCLUSION_VIEW = 2;
constexpr std::uint8_t OCCLUSION_VIEW_PENDING = 1;

}

struct SavedProjection {
    engine::Matrix4x4<float> projection;
    engine::Matrix4x4<float> secondary_projection;
    std::uint8_t sample_offset_was_applied = 0;
    std::uint8_t saved = 0;
    std::uint8_t sample_offset_translated = 0;
    engine::Vector2<float> sample_offset;
};

namespace {

void bind_without_clear(RendererContext* context, engine::FrameBuffer* target, ViewportRectangle const* rectangle) {
    RenderTargetClear const clear_buffers{};
    context->set_render_target(target, rectangle, &clear_buffers);
}

void clear(RendererContext* context, ClearBuffer buffers, std::uint32_t color) {
    context->clear(&buffers, color, 0);
}

}

void Main::restore_projection(ViewState* view_state, SavedProjection const& saved) {
    view_state->projection = saved.projection;
    view_state->secondary_projection = saved.secondary_projection;
    view_state->flags = with_flag(view_state->flags, ViewStateFlag::translated_projection, saved.sample_offset_was_applied != 0);
}

namespace {

void reapply_perspective(ViewState* view_state, SavedProjection const& saved, float near, float far) {
    view_state->set_perspective(view_state->tangents, view_state->secondary_tangents, near, far);
    if (saved.sample_offset_translated != 0) {
        view_state->translate_projection_xy(saved.sample_offset);
    }
    engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
}

bool lightning_visible(WeatherManager const* weather) {
    return weather != nullptr && weather->lightning.enabled && weather->lightning_distance < 0.5f;
}

void await_occlusion_view(SoftwareOcclusionBufferState& buffer, RendererContext* context, std::size_t view, std::size_t progress, bool head_mounted) {
    auto* state = buffer.occlusion.get();
    if (state->view_progress[progress] != engine::ViewProgress::ready && ((engine::frame_latency_mode() == engine::FrameLatencyMode::single_buffered) | head_mounted) == 1) {
        context->flush_commands();
        state = buffer.occlusion.get();
    }
    buffer.views_pending[view] = 2;
    state->view_ready_semaphores[view].wait();
}

void notify_pass_listeners(std::vector<engine::IntrusivePointer<EditObjectDrawObject>> const& listeners, ViewState* view_state) {
    for (auto const& listener : listeners) {
        engine::GameObject* const object = listener.get();
        auto const index = object->select_level_of_detail(*view_state);
        if (index != -1) {
            object->render(view_state, index);
        }
    }
}

}

std::uint16_t Main::post_effect_flags(std::uint32_t render_flags, bool head_mounted) {
    std::uint16_t effects = 0;
    if (!((render_flags & chromatic_aberration_render_flag) == 0 || head_mounted) && engine::ChromaticAberration::instance().strength != 0.0f) {
        effects = 0x1;
    }
    if ((render_flags & post_process_render_flag) != 0) {
        effects |= POST_PROCESS_EFFECT;
    }
    if (engine::desaturation != 0.0f) {
        effects |= 0x10;
    }
    if (engine::brightness() != 1.0f) {
        effects |= 0x20;
    }
    if (engine::contrast != 0.0f) {
        effects |= 0x40;
    }
    auto const& balance = engine::color_balance();
    if (balance.x != 1.0f || balance.y != 1.0f || balance.z != 1.0f) {
        effects |= 0x80;
    }
    if (engine::sharpness != 0.0f) {
        effects |= 0x200;
    }
    if (engine::fade_active) {
        effects |= 0x100;
    }
    if ((render_flags & vignette_render_flag) != 0) {
        effects |= 0x4;
    }
    return effects;
}

void Main::copy_linear_depth(RendererContext* context, MainView* view, ViewState* view_state, bool partial_viewport, ViewPassType pass_type) const {
    auto const flags = depth_copy_draw_flags;
    engine::DynamicDraw* draw = nullptr;
    if (partial_viewport) {
        ViewportRectangle const full = {.x = 0, .y = 0, .width = view->size.width, .height = view->size.height};
        bind_without_clear(context, view->linear_depth_frame_buffer.get(), &full);
        ASSERT(engine::frame_buffer_usage(engine::render_target_attachment_bits) == engine::FrameBufferUsage::linear_depth);
        auto const depth = pass_type == ViewPassType::water_reflection ? REFLECTION_DEPTH_CLEAR : DEFAULT_DEPTH_CLEAR;
        context->set_depth_range(1.0f, 1.0f);
        draw = engine::begin_dynamic_draw(context, renderer_objects.clear_depth_shader.get(), &flags);
        auto& parameter = engine::mutable_program_environment_parameters()[0];
        parameter.x = depth;
        parameter.z = 0;
        parameter.w = 0;
        parameter.y = 0;
        draw->draw_fullscreen_depth_triangle({.width = full.width, .height = full.height});
    } else {
        ASSERT(engine::frame_buffer_usage(engine::render_target_attachment_bits) == engine::FrameBufferUsage::linear_depth);
        auto const depth = pass_type == ViewPassType::water_reflection ? REFLECTION_DEPTH_CLEAR : DEFAULT_DEPTH_CLEAR;
        context->set_depth_range(1.0f, 1.0f);
        draw = engine::begin_dynamic_draw(context, renderer_objects.clear_depth_shader.get(), &flags);
        auto& parameter = engine::mutable_program_environment_parameters()[0];
        parameter.x = depth;
        parameter.z = 0;
        parameter.w = 0;
        parameter.y = 0;
        draw->draw_fullscreen_depth_triangle(view_state->viewport.size());
    }
    engine::end_dynamic_draw(draw);
    context->set_depth_range(0.0f, 1.0f);
}

void MainContext::render_light_volumes(RendererContext* renderer_context, MainView* view, engine::gui::Rect const* viewport) {
    auto* const target = view->previous_linear_depth_frame_buffer.get();
    ASSERT(target != nullptr);
    bind_without_clear(renderer_context, target, viewport);
    auto const flags = scene_resolve_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(renderer_context, global_material_shaders.copy_depth_shader.get(), &flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->resolved_linear_depth_texture);
    draw->draw_fullscreen_triangle(viewport->size(), view->size, viewport);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
}

void MainContext::render_projected_decals(RendererContext* renderer_context, ViewState const* view_state, MainView const* view,
                                          std::vector<ProjectedDecalInstance>& decals, bool final_pass) {
    if (decals.empty()) {
        return;
    }
    std::sort(decals.begin(), decals.end(), [](ProjectedDecalInstance const& first, ProjectedDecalInstance const& second) {
        return std::less<>{}(first.decal.texture.get(), second.decal.texture.get());
    });
    auto& volumes = projected_decal_volumes[engine::is_multisample(view->msaa) ? 1 : 0];
    auto const size = view->size;
    auto const sample_offset = final_pass ? view_state->sample_offset : engine::Vector2<float>{};
    auto& parameters = engine::mutable_program_environment_parameters();
    engine::compute_viewport_unprojection(engine::RendererStaticFlags::instance().texture_origin_upper_left, &view_state->viewport, &size,
                                        has_flag(view_state->flags, ViewStateFlag::orthographic) ? &view_state->projection : nullptr,
                                        &view_state->tangents, &sample_offset.x, std::span(parameters).first<3>());
    parameters[3] = {.x = 1.0f / static_cast<float>(size.width), .y = 1.0f / static_cast<float>(size.height), .z = 0.0f, .w = 0.0f};
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->linear_depth_texture);
    engine::set_global_texture(NORMAL_TEXTURE_SLOT, view->normal_texture);
    auto const* bound_texture = decals.front().decal.texture.get();
    if (bound_texture != nullptr) {
        engine::set_global_texture(DECAL_TEXTURE_SLOT, decals.front().decal.texture);
    }
    for (auto const& instance : decals) {
        auto const& decal = instance.decal;
        if (decal.texture.get() != bound_texture) {
            engine::flush_render_queue(renderer_context);
            engine::set_global_texture(DECAL_TEXTURE_SLOT, decal.texture);
            bound_texture = decal.texture.get();
        }
        auto const parameters_block = engine::take_entity_parameters(PROJECTED_DECAL_PARAMETER_COUNT);
        auto const& center = decal.box.center;
        auto const& half_extents = decal.box.half_extents;
        engine::Matrix4x3rm<float> const box_matrix = {
            .rows = {{{half_extents.x, 0.0f, 0.0f, center.x}, {0.0f, half_extents.y, 0.0f, center.y}, {0.0f, 0.0f, half_extents.z, center.z}}}};
        auto const cube = view_state->view * instance.world * box_matrix;
        engine::Matrix4x3rm<float> eye_to_box;
        cube.invert_affine_into(eye_to_box);
        auto& values = parameters_block->values;
        for (std::size_t row = 0; row != cube.rows.size(); ++row) {
            auto const& cube_row = cube.rows[row];
            auto const& eye_row = eye_to_box.rows[row];
            values[row] = {.x = cube_row[0], .y = cube_row[1], .z = cube_row[2], .w = cube_row[3]};
            values[row + 3] = {.x = eye_row[0], .y = eye_row[1], .z = eye_row[2], .w = eye_row[3]};
        }
        values[6] = {.x = decal.uv_scale.x, .y = decal.uv_scale.y, .z = decal.debug_box ? 1.0f : 0.0f, .w = decal.alpha};
        auto const inside = std::fabs(eye_to_box.rows[1][3]) < 1.0f && std::fabs(eye_to_box.rows[0][3]) < 1.0f && std::fabs(eye_to_box.rows[2][3]) < 1.0f;
        auto& volume = volumes[inside ? 1 : 0];
        engine::submit_index_slice(volume.input_layout.get(), &volume.index_slice, parameters_block.get(), 0);
    }
    engine::flush_render_queue(renderer_context);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 3);
}

void Main::add_projected_decal(ProjectedDecal const& decal, engine::Matrix4x3rm<float> const& world) {
    if (!collects_projected_decals) {
        return;
    }
    projected_decals.push_back({.decal = decal, .world = world});
}

void render_engine_owned_instance(EngineOwnedInstance* instance, ParticleLighting* helper, engine::ViewState* view_state,
                                  engine::Matrix4x3rm<float> const* orientation) {
    if (instance->visible == 0) {
        return;
    }
    auto* const first = instance->first_element;
    if (first == nullptr) {
        return;
    }
    auto const element_position = [](EngineOwnedInstanceElement const* element) {
        if (element->transform_owner == nullptr) {
            return element->position;
        }
        engine::Vector3<float> transformed;
        engine::transform_point_matrix4x3rm_dispatched(element->transform_owner->transform, element->position, transformed);
        return transformed;
    };
    auto position = element_position(first);
    std::uint64_t count = 1;
    for (auto* element = first->next; element != nullptr; element = element->next) {
        auto const addend = element_position(element);
        position.x = position.x + addend.x;
        position.y = position.y + addend.y;
        position.z = position.z + addend.z;
        count = count + 1;
    }
    if (count >= 2) {
        auto const divisor = static_cast<float>(count);
        position.x = position.x / divisor;
        position.y = position.y / divisor;
        position.z = position.z / divisor;
    }
    auto const delta_x = view_state->camera_position.x - position.x;
    auto const delta_y = view_state->camera_position.y - position.y;
    auto const delta_z = view_state->camera_position.z - position.z;
    auto const distance = std::sqrt(delta_x * delta_x + delta_y * delta_y + delta_z * delta_z);
    if (!(distance < instance->maximum_distance)) {
        return;
    }
    if (instance->bounds_holder != nullptr) {
        std::uint32_t plane_mask = 0xffffffff;
        if (!view_state->intersects_oriented_box(instance->bounds_holder->box, plane_mask)) {
            return;
        }
    } else if (instance->bounding_radius != std::numeric_limits<float>::max()) {
        engine::Vector4<float> const sphere = {.x = position.x, .y = position.y, .z = position.z, .w = instance->bounding_radius};
        if (!view_state->frustum.intersects_sphere(sphere)) {
            return;
        }
    }
    instance->last_frame = engine::rendered_frame_count();
    if (!instance->bounds_test_enabled) {
        return;
    }
    std::uint32_t plane_mask = 0xffffffff;
    if (!view_state->intersects_axis_aligned_box(instance->axis_aligned_bounds, plane_mask)) {
        return;
    }
    helper->queue_bounds(view_state, &instance->axis_aligned_bounds);
    for (auto* element = instance->first_element; element != nullptr; element = element->next) {
        for (std::int32_t index = 0; index < element->part_count; ++index) {
            render_engine_owned_part(element->parts[index], element, nullptr, view_state, orientation);
        }
    }
}

void render_engine_owned_object(std::vector<std::weak_ptr<void>> const& entries, ParticleLighting* helper, engine::ViewState* view_state) {
    bool orientation_ready = false;
    engine::Matrix4x3rm<float> orientation;
    for (auto& entry : entries) {
        auto const owned = entry.lock();
        if (owned == nullptr) {
            continue;
        }
        if (!orientation_ready) {
            engine::Vector3<float> up;
            engine::Vector3<float> right;
            view_state->up_and_right(up, right);
            engine::Vector3<float> forward;
            engine::cross_dispatched(right, up, forward);
            orientation.rows = {{{right.x, up.x, forward.x, 0.0f}, {right.y, up.y, forward.y, 0.0f}, {right.z, up.z, forward.z, 0.0f}}};
        }
        render_engine_owned_instance(static_cast<EngineOwnedInstance*>(owned.get()), helper, view_state, &orientation);
        orientation_ready = true;
    }
}

void Main::resolve_temporal_antialiasing(RendererContext* context, MainView* view, ViewState* view_state, bool subpixel_morphological,
                                           std::uint8_t const* setup_flag) {
    auto* const helper = view->ambient_occlusion.get();
    if (helper == nullptr) {
        return;
    }
    auto* const state = helper->state.get();
    if (state == nullptr || state->requested_mode != engine::SmaaBuildState::ready) {
        return;
    }
    ASSERT(view->motion_vector_texture != nullptr);
    RenderTargetClear const clear_buffers{};
    context->set_render_target(view->motion_vector_frame_buffer.get(), &view_state->viewport, &clear_buffers);
    auto const motion_flags = scene_resolve_draw_flags;
    auto* const motion_draw = engine::begin_dynamic_draw(context, renderer_objects.static_motion_vectors_shader.get(), &motion_flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->linear_depth_texture);
    auto const size = view->size;
    auto const offset = view_state->sample_offset;
    auto& parameters = engine::mutable_program_environment_parameters();
    engine::compute_viewport_unprojection(engine::RendererStaticFlags::instance().texture_origin_upper_left,
                                        &view_state->viewport, &size,
                                        has_flag(view_state->flags, ViewStateFlag::orthographic) ? &view_state->projection : nullptr,
                                        &view_state->tangents, &offset.x, std::span(parameters).first<3>());
    auto projection = view_state->projection;
    if (!has_flag(view_state->flags, ViewStateFlag::translated_projection)) {
        projection.translate_globally_xy(view_state->sample_offset);
    }
    auto const& transformation = view_state->eye_index == 1 ? view->previous_view_second_eye : view->previous_view_first_eye;
    auto const world_to_view = transformation * view_state->camera;
    engine::Matrix4x4<float> expanded;
    engine::convert_to_matrix4x4(world_to_view, expanded);
    engine::Matrix4x4<float> combined;
    engine::multiply_matrix4x4_dispatched(projection, expanded, combined);
    auto const& columns = combined.columns;
    parameters[3] = {.x = columns[0].x, .y = columns[1].x, .z = columns[2].x, .w = columns[3].x};
    parameters[4] = {.x = columns[0].y, .y = columns[1].y, .z = columns[2].y, .w = columns[3].y};
    parameters[5] = {.x = columns[0].z, .y = columns[1].z, .z = columns[2].z, .w = columns[3].z};
    parameters[6] = {.x = columns[0].w, .y = columns[1].w, .z = columns[2].w, .w = columns[3].w};
    auto const motion_size = view->size;
    motion_draw->draw_fullscreen_triangle(view_state->viewport.size(), motion_size, &view_state->viewport);
    engine::end_dynamic_draw(motion_draw);
    context->set_render_target(view->forward_frame_buffer.get(), &view_state->viewport, &clear_buffers);
    auto const modulus_flags = scene_resolve_draw_flags;
    auto* const modulus_draw = engine::begin_dynamic_draw(context, renderer_objects.motion_vector_modulus_shader.get(), &modulus_flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->motion_vector_texture);
    auto const modulus_size = view->size;
    modulus_draw->draw_fullscreen_triangle(view_state->viewport.size(), modulus_size, &view_state->viewport);
    engine::end_dynamic_draw(modulus_draw);
    state->copy_emission_pass(context, view, &view_state->viewport, engine::exposure_value());
    state->edge_detection_pass(context, &view_state->viewport);
    state->blending_weight_pass(context, &view_state->viewport, setup_flag[1]);
    state->neighborhood_blending_emission_pass(context, view, &view_state->viewport);
    state->resolve_temporal_pass(context, view, view_state, subpixel_morphological, 0.0f);
}

void Main::resolve_multisampled_scene(RendererContext* context, MainView* view, ViewState* view_state) {
    scene_resolve_pending = false;
    if (!multisampled(view)) {
        return;
    }
    std::int32_t samples = view->msaa;
    engine::Renderer::instance()->get_integer(engine::RendererInteger::multisample_samples, &samples);
    std::size_t mode = 0;
    if (samples == 2) {
        mode = 0;
    } else if (samples == 8) {
        mode = 2;
    } else if (samples == 4) {
        mode = 1;
    } else {
        engine::throw_runtime_exception("Invalid msaa mode");
    }
    auto* const target = view->resolved_linear_depth_frame_buffer.get();
    ASSERT(target != nullptr);
    auto clear_buffers = RenderTargetClear::color;
    if (view_state->viewport.width != target->width || view_state->viewport.height != target->height) {
        ViewportRectangle const full = {.x = 0, .y = 0, .width = target->width, .height = target->height};
        bind_without_clear(context, target, &full);
        clear(context, ClearBuffer::color, 0);
        clear_buffers = {};
    }
    context->set_render_target(target, &view_state->viewport, &clear_buffers);
    auto const flags = depth_copy_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, renderer_objects.resolve_depth_shaders[mode].get(), &flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->linear_depth_texture);
    draw->draw_fullscreen_depth_triangle(view_state->viewport.size());
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
}

void SoftwareOcclusionBufferState::wait_for_refraction_occlusion(RendererContext* context, bool head_mounted) {
    if (views_pending[REFRACTION_OCCLUSION_VIEW] != OCCLUSION_VIEW_PENDING) {
        return;
    }
    await_occlusion_view(*this, context, REFRACTION_OCCLUSION_VIEW, REFRACTION_OCCLUSION_VIEW, head_mounted);
}

void Main::resolve_scene_to_postfx(RendererContext* context, MainView* view, ViewState* view_state) const {
    if ((view->flags & presented_view_flag) != 0) {
        return;
    }
    auto* const target = view->postfx_frame_buffers[view->postfx_current_index].get();
    ASSERT(target != nullptr);
    auto const render_flags = view_state->render_flags;
    bind_without_clear(context, target, &view_state->viewport);
    std::size_t shader_index = 0;
    auto scale = 1.0f;
    if (auto const msaa = view->msaa; msaa != 0) {
        std::int32_t samples = msaa;
        engine::Renderer::instance()->get_integer(engine::RendererInteger::multisample_samples, &samples);
        std::size_t mode = 0;
        if (samples == 2) {
            mode = 1;
        } else if (samples == 8) {
            mode = 3;
        } else if (samples == 4) {
            mode = 2;
        } else {
            engine::throw_runtime_exception("Invalid msaa mode");
        }
        shader_index = (render_flags & temporal_multisampling_render_flag) != 0 ? mode : PLAIN_TONE_MAPPING_SHADER;
    }
    auto const flags = scene_resolve_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, renderer_objects.tone_mapping_shaders[shader_index].get(), &flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->scene_color_texture);
    if (shader_index != 0 && shader_index != PLAIN_TONE_MAPPING_SHADER) {
        scale = shader_index != 1 ? 1.0f : 0.5f;
        scale = shader_index == 2 ? 0.25f : scale;
        scale = shader_index == 3 ? 0.125f : scale;
    }
    auto& parameter = engine::mutable_program_environment_parameters()[0];
    parameter.x = scale * engine::exposure_value();
    parameter.y = scale;
    parameter.z = 0;
    parameter.w = 0;
    auto const size = view->size;
    draw->draw_fullscreen_triangle(view_state->viewport.size(), size, &view_state->viewport);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
}

void Main::render_eye_view(RendererContext* context, ViewState* view_state, engine::StereoViewSetup const* setup, MainView* view,
                             engine::LightRenderLists* lights, bool first_eye, bool final_pass) {
    engine::render_target_attachment_bits &= ~engine::RenderTargetAttachmentBit::sun_shadows;
    engine::RenderLayerFilter::instance().set(&DEPTH_LAYERS, false);
    auto const state = application_state();
    auto* const park = state == ApplicationState::menu || state == ApplicationState::editor || state == ApplicationState::play ? rendered_park : nullptr;
    auto const head_mounted = !gui_layout_pending && head_mounted_mode();
    auto const pass_type = view_state->pass_type;
    auto const* const rectangle = &view_state->viewport;
    auto const* const viewport = &view_state->viewport;
    if (park == nullptr || gui_layout_pending) {
        if (pass_type != ViewPassType::main) {
            return;
        }
        bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
        if (has_flag(view_state->flags, ViewStateFlag::depth_only)) {
            context->insert_marker("onRenderGBuffer: Clear Z/Stencil");
            clear(context, CLEAR_DEPTH_AND_STENCIL, 0);
        } else {
            context->insert_marker("onRenderGBuffer: Clear Color/Z/Stencil");
            clear(context, CLEAR_ALL_BUFFERS, view_state->clear_color);
        }
        resolve_scene_to_postfx(context, view, view_state);
        view->bind_postfx_target(context, viewport, {});
        if (has_flag(view_state->flags, ViewStateFlag::gui) && !(view == main_view.get() && gui_drawn_after_present())) {
            render_gui_layer(context, setup, first_eye, false);
        }
        auto* const post_effects = view->ambient_occlusion.get();
        if (post_effects == nullptr || !head_mounted || (view_state->render_flags & post_process_render_flag) == 0) {
            return;
        }
        engine::PostEffectFlags const effects = {.effects = POST_PROCESS_EFFECT, .blend_weight_shader_type = 0};
        post_effects->render_post_effects(context, view, view_state, &effects, &engine::ChromaticAberration::instance());
        return;
    }
    SavedProjection saved;
    if (pass_type == ViewPassType::main && (view_state->sample_offset.x != 0.0f || view_state->sample_offset.y != 0.0f)) {
        auto const flags = view_state->flags;
        saved.sample_offset_was_applied = has_flag(flags, ViewStateFlag::translated_projection) ? 1 : 0;
        ASSERT(!has_flag(flags, ViewStateFlag::translated_projection));
        saved.projection = view_state->projection;
        saved.secondary_projection = view_state->secondary_projection;
        saved.sample_offset = view_state->sample_offset;
        view_state->translate_projection_xy(saved.sample_offset);
        saved.saved = 1;
        saved.sample_offset_translated = 1;
        engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
    }
    auto const render_flags = view_state->render_flags;
    auto const shadows_available = engine::engine_option(engine::EngineOption::shadows_available);
    auto const updates_coverage =
        software_occlusion_culling_mode() != OcclusionCullingMode::off && main_view.get() == view && application_state() != ApplicationState::editor;
    lights->prepare(view_state);
    auto const partial_viewport = viewport->x > 0 || viewport->y > 0 || viewport->width < view->size.width || viewport->height < view->size.height;
    auto* const terrain = park->terrain.get();
    std::uint32_t sky_layer = 0;
    if (park->sky_object != nullptr || park->day_sim != nullptr) {
        sky_layer = (view_state->render_layer_mask >> 11) & 1;
    }
    auto const view_flags = view_state->flags;
    auto const skips_color = pass_type == ViewPassType::water_reflection || has_flag(view_flags, ViewStateFlag::depth_only);
    std::uint32_t clears_color = skips_color ? 0 : 1;
    if (!skips_color && sky_layer != 0) {
        clears_color = has_flag(view_flags, ViewStateFlag::own_clear_color) ? 1 : 0;
    }
    auto const secondary_pass = pass_type != ViewPassType::main;
    view->begin_render(viewport);
    if (auto* const motion_vectors = view->motion_vector_frame_buffer.get(); motion_vectors != nullptr && !secondary_pass) {
        if (auto const* const settings = mutable_settings();
            settings != nullptr && (settings->fsaa == AntialiasingMode::smaa_temporal_2x || settings->fsaa == AntialiasingMode::taa_and_smaa)) {
            clears_color |= (render_flags & temporal_antialiasing_render_flag) >> 15;
            auto const clear_motion_vectors = RenderTargetClear::color;
            context->set_render_target(motion_vectors, rectangle, &clear_motion_vectors);
        }
    }
    bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
    std::uint32_t clear_color_value = 0;
    auto clear_buffers = CLEAR_DEPTH_AND_STENCIL;
    if (clears_color != 0) {
        clear_color_value = !has_flag(view_state->flags, ViewStateFlag::own_clear_color) && (render_flags & sky_render_flag) != 0 ? park->environment->fog_color
                                                                                                                         : view_state->clear_color;
        clear_buffers = CLEAR_ALL_BUFFERS;
    }
    context->insert_marker("onRenderGBuffer: Clear");
    clear(context, clear_buffers, clear_color_value);
    auto fog_density = 0.0f;
    engine::Vector4<float> fog_color;
    auto has_sky_fog = false;
    if ((render_flags & sky_render_flag) != 0) {
        has_sky_fog = park->sky_fog(&fog_density, &fog_color);
    }
    engine::disable_fog();
    std::uint32_t depth_copy_pending = 1;
    auto const enters_background = pass_type == ViewPassType::main || pass_type == ViewPassType::water_refraction ||
                                   (pass_type == ViewPassType::water_reflection && render_water_flags().camera_under_water);
    if (enters_background && (view_state->render_layer_mask & 0x800) != 0) {
        auto* const background = park->background.get();
        auto* const water = park->water.get();
        auto const has_scene_objects = !park->background_scene_objects.empty();
        auto const background_depth_only = ((render_flags >> 3) & 1) != 0;
        if (has_scene_objects) {
            render_background_scene_objects(context, view_state, park, pass_type == ViewPassType::main, background_depth_only);
        }
        if (has_sky_fog) {
            engine::set_fog(&fog_color, fog_density);
        } else {
            engine::disable_fog();
        }
        auto renders_objects = true;
        if (background != nullptr) {
            auto const plane = horizontal_plane(2.0f);
            view_state->set_plane(WATER_CLIP_PLANE_INDEX, plane);
            engine::set_clip_plane(&plane);
        } else if (water == nullptr && !has_scene_objects) {
            renders_objects = false;
        }
        auto restores_perspective = false;
        auto saved_near = 0.0f;
        auto saved_far = 0.0f;
        if (renders_objects) {
            context->insert_marker("backgroundobject");
            auto const background_flags = view_state->flags;
            if (has_flag(background_flags, ViewStateFlag::perspective)) {
                auto const view_distance = park->background_view_distance;
                auto const boundary = park->background_boundary;
                saved_far = view_state->far;
                saved_near = view_state->near;
                auto const camera_x = std::fabs(view_state->camera_position.x);
                auto const camera_z = std::fabs(view_state->camera_position.z);
                auto near_distance = view_distance / saved_far * saved_near;
                auto const extent = camera_x < camera_z ? camera_z : camera_x;
                auto const reach = near_distance + extent;
                auto const limit = boundary + -1.0f;
                if (reach > limit) {
                    near_distance = limit - extent;
                    if (near_distance < BACKGROUND_MINIMUM_NEAR) {
                        near_distance = BACKGROUND_MINIMUM_NEAR;
                    }
                }
                auto const far_distance = !(view_distance <= near_distance) ? view_distance : near_distance + BACKGROUND_MINIMUM_NEAR;
                view_state->set_perspective(view_state->tangents, view_state->secondary_tangents, near_distance, far_distance);
                if (saved.sample_offset_translated != 0) {
                    view_state->translate_projection_xy(saved.sample_offset);
                }
                engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
            }
            view->begin_render(viewport);
            bind_without_clear(context, view->linear_depth_frame_buffer.get(), rectangle);
            engine::RenderLayerFilter::instance().set(&DEPTH_LAYERS, false);
            if (park->background != nullptr) {
                park->background->render(view_state);
            }
            park->render_background_object_trees(view_state);
            park->render_water_tree(view_state, pass_type);
            engine::flush_render_queue(context);
            copy_linear_depth(context, view, view_state, partial_viewport, pass_type);
            bind_without_clear(context, view->deferred_frame_buffer.get(), rectangle);
            engine::RenderLayerFilter::instance().set(&ALL_LAYERS, true);
            if (park->background != nullptr) {
                park->background->render(view_state);
            }
            park->render_background_object_trees(view_state);
            restores_perspective = has_flag(background_flags, ViewStateFlag::perspective);
            park->render_water_tree(view_state, pass_type);
            engine::flush_render_queue(context);
            depth_copy_pending = 0;
        }
        auto* const weather = park->weather.get();
        auto resolved = false;
        if (engine::deferred_render_items_pending() || lightning_visible(weather)) {
            if (multisampled(view)) {
                resolve_multisampled_scene(context, view, view_state);
                view->bind_resolved_depth(viewport);
            }
            resolved = true;
        }
        bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
        if (resolved) {
            auto pass_flags = final_pass ? LitPassFlag::final_pass : LitPassFlag{};
            if (pass_type == ViewPassType::water_reflection) {
                pass_flags |= LitPassFlag::underwater;
            }
            render_park_scene(context, park, view, view_state, lights, &pass_flags);
            engine::RenderLayerFilter::instance().set(&ALL_LAYERS, true);
            engine::flush_render_queue(context);
            engine::flush_render_queue_layers(context);
        } else {
            engine::RenderLayerFilter::instance().set(&ALL_LAYERS, true);
        }
        if (background != nullptr) {
            view_state->clear_plane(WATER_CLIP_PLANE_INDEX);
            engine::clear_clip_plane();
        }
        if (restores_perspective) {
            reapply_perspective(view_state, saved, saved_near, saved_far);
        }
        engine::disable_fog();
        if (!has_scene_objects) {
            render_background_scene_objects(context, view_state, park, pass_type == ViewPassType::main, background_depth_only);
        }
        if (lightning_visible(weather)) {
            weather->render_lightning(context, view_state);
        }
        context->insert_marker("onPreRenderPass: ClearZ/Stencil after BO");
        clear(context, resolved ? CLEAR_DEPTH_AND_STENCIL : ClearBuffer::depth, 0);
    }
    auto& occlusion_buffer = occlusion_buffers[first_eye ? 0 : 1];
    if (has_sky_fog && pass_type != ViewPassType::water_reflection) {
        engine::set_fog(&fog_color, fog_density);
    } else {
        engine::disable_fog();
    }
    auto const saved_layer_mask = view_state->render_layer_mask;
    std::uint32_t underwater = 0;
    std::uint32_t renders_water = 0;
    if (pass_type == ViewPassType::water_reflection) {
        auto above_water = false;
        if (render_water_flags().camera_under_water && !has_flag(view_state->flags, ViewStateFlag::orthographic)) {
            std::int32_t index = 0;
            auto strength = 0.0f;
            above_water = !park->find_sound_environment(0, view_state->camera_position, index, strength);
        }
        auto const plane = engine::Plane<float>::from_vector(water_reflection_clip_plane(terrain, above_water));
        view_state->set_plane(WATER_CLIP_PLANE_INDEX, plane);
        engine::set_clip_plane(&plane);
        engine::SoftwareOcclusionState* occlusion = nullptr;
        if (software_occlusion_culling_mode() != OcclusionCullingMode::off && occlusion_buffer.views_pending[REFLECTION_OCCLUSION_VIEW] != 0) {
            if (occlusion_buffer.views_pending[REFLECTION_OCCLUSION_VIEW] == OCCLUSION_VIEW_PENDING) {
                await_occlusion_view(occlusion_buffer, context, REFLECTION_OCCLUSION_VIEW, REFLECTION_OCCLUSION_VIEW, head_mounted);
            }
            occlusion = occlusion_buffer.occlusion.get();
            occlusion->view_index = 0;
        }
        view_state->occlusion_state = occlusion;
        underwater = 1;
        view->begin_render(viewport);
        renders_water = terrain != nullptr ? 1 : 0;
    } else if (pass_type == ViewPassType::water_refraction) {
        auto const plane = engine::Plane<float>::from_vector(water_clip_plane(terrain));
        view_state->set_plane(WATER_CLIP_PLANE_INDEX, plane);
        engine::set_clip_plane(&plane);
        if (render_water_flags().water_surface_visible) {
            view_state->render_layer_mask = 0;
        } else if (software_occlusion_culling_mode() != OcclusionCullingMode::off && occlusion_buffer.views_pending[REFRACTION_OCCLUSION_VIEW] != 0) {
            occlusion_buffer.wait_for_refraction_occlusion(context, head_mounted);
            auto* const occlusion = occlusion_buffer.occlusion.get();
            occlusion->view_index = 1;
            view_state->occlusion_state = occlusion;
        } else {
            view_state->occlusion_state = nullptr;
        }
        view->begin_render(viewport);
        renders_water = terrain != nullptr ? 1 : 0;
    } else if (terrain == nullptr) {
        view->begin_render(viewport);
    } else {
        auto camera_underwater = false;
        if (view_state->camera_position.y < CAMERA_WATER_HEIGHT && !has_flag(view_state->flags, ViewStateFlag::orthographic)) {
            std::int32_t index = 0;
            auto strength = 0.0f;
            camera_underwater = !park->find_sound_environment(0, view_state->camera_position, index, strength);
        }
        if (camera_underwater) {
            underwater = 1;
            engine::set_engine_option(engine::EngineOption::water_cutout, true);
        } else if (engine::RenderOptions::instance().water_reflection && !park->view_above_water(view_state)) {
            view_state->set_plane(WATER_CLIP_PLANE_INDEX, horizontal_plane(CAMERA_WATER_HEIGHT));
        }
        if (software_occlusion_culling_mode() != OcclusionCullingMode::off && occlusion_buffer.views_pending[PRIMARY_OCCLUSION_VIEW] != 0) {
            if (occlusion_buffer.views_pending[PRIMARY_OCCLUSION_VIEW] == OCCLUSION_VIEW_PENDING) {
                await_occlusion_view(occlusion_buffer, context, PRIMARY_OCCLUSION_VIEW, 3, head_mounted);
            }
            auto* const occlusion = occlusion_buffer.occlusion.get();
            occlusion->view_index = 2;
            view_state->occlusion_state = occlusion;
        } else {
            view_state->occlusion_state = nullptr;
        }
        view->begin_render(viewport);
        renders_water = 1;
        if (pass_type == ViewPassType::main && (view_state->render_layer_mask & WATER_RENDER_LAYER) != 0 && terrain->water_visible) {
            if (auto* const cutout_target = view->light_shafts_frame_buffer.get(); cutout_target != nullptr) {
                context->insert_marker("Render water cutout polys");
                auto* const target = view->light_shafts_frame_buffer.get();
                ViewportRectangle const full = {.x = 0, .y = 0, .width = target->width, .height = target->height};
                RenderTargetClear const keep_buffers{};
                context->set_render_target(target, &full, &keep_buffers);
                clear(context, ClearBuffer::color, 0);
                terrain->render_water_cutout_polygons(context, view_state);
            }
        }
    }
    bind_without_clear(context, view->linear_depth_frame_buffer.get(), rectangle);
    engine::RenderLayerFilter::instance().set(&NO_LAYERS, false);
    ASSERT(draw_tree_edit_objects() == nullptr);
    render_terrain_pass(context, park, view_state, true, view);
    if (renders_water != 0 && (pass_type == ViewPassType::water_reflection || (render_water_flags().camera_under_water && !secondary_pass))) {
        if (saved.saved == 0) {
            terrain->render_water_surface(context, view_state, true, pass_type == ViewPassType::water_reflection);
        } else {
            auto const reflection = pass_type == ViewPassType::water_reflection;
            restore_projection(view_state, saved);
            saved.saved = 0;
            engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
            terrain->render_water_surface(context, view_state, true, reflection);
            if (saved.sample_offset_translated != 0) {
                view_state->translate_projection_xy(saved.sample_offset);
                saved.saved = 1;
            }
            engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
        }
    }
    ASSERT(draw_tree_edit_objects() == nullptr);
    engine::flush_render_queue(context);
    engine::flush_render_queue_layers(context);
    if (depth_copy_pending != 0) {
        copy_linear_depth(context, view, view_state, partial_viewport, pass_type);
    }
    view->begin_render(viewport);
    bind_without_clear(context, view->deferred_frame_buffer.get(), rectangle);
    engine::RenderLayerFilter::instance().set(&ALL_LAYERS, true);
    ASSERT(draw_tree_edit_objects() == nullptr);
    collects_projected_decals = true;
    render_terrain_pass(context, park, view_state, false, view);
    collects_projected_decals = false;
    auto& pending_shaders = engine::PendingShaders::instance();
    if (!pending_shaders.diffuse_decal_shaders.empty() || !projected_decals.empty()) {
        bind_without_clear(context, view->diffuse_decal_frame_buffer.get(), rectangle);
        pending_shaders.diffuse_decal_pass = true;
        if (!projected_decals.empty()) {
            this->context->render_projected_decals(context, view_state, view, projected_decals, final_pass);
            projected_decals.clear();
        }
        engine::flush_render_queue(context);
        pending_shaders.diffuse_decal_pass = false;
    }
    if (pass_type == ViewPassType::main) {
        auto* const helper = particle_lighting.get();
        auto const frame = engine::rendered_frame_count();
        if (static_cast<std::uint32_t>(helper->sampled_frame) != frame) {
            helper->samples_stale = true;
            helper->sampled_frame = static_cast<std::int32_t>(frame);
        }
        if ((render_flags & precipitation_render_flag) != 0) {
            if (!render_water_flags().camera_under_water) {
                if (auto* const weather = park->weather.get(); weather != nullptr) {
                    engine::Vector3<float> camera_velocity = {};
                    if (auto const* const views = play_views_instance(); views != nullptr) {
                        camera_velocity = views->camera_velocity;
                    }
                    weather->render_precipitation(helper, view_state, &camera_velocity);
                }
            }
            if (Play::instance() != nullptr) {
                if (auto const* const entries = engine::engine_owned_instances.get(); entries != nullptr) {
                    render_engine_owned_object(*entries, particle_lighting.get(), view_state);
                }
            }
        }
    }
    engine::prepare_render_queue();
    auto ambient_occlusion_rendered = false;
    if ((render_flags & ambient_occlusion_render_flag) != 0 && (head_mounted ? mutable_settings()->ssao_vr : mutable_settings()->ssao) &&
        view->ambient_occlusion != nullptr) {
        auto const ready = view->ambient_occlusion->ambient_occlusion_ready();
        scene_resolve_pending = true;
        if (ready) {
            scene_resolve_pending = false;
            if (multisampled(view)) {
                resolve_multisampled_scene(context, view, view_state);
            }
            view->ambient_occlusion->render_ambient_occlusion(context, view, view_state, pass_type == ViewPassType::main);
            ambient_occlusion_rendered = true;
        }
    } else {
        scene_resolve_pending = true;
    }
    if (updates_coverage) {
        if (scene_resolve_pending) {
            scene_resolve_pending = false;
            if (multisampled(view)) {
                resolve_multisampled_scene(context, view, view_state);
            }
        }
        engine::Vector4<float> const ground_plane = {.x = 0.0f, .y = 1.0f, .z = 0.0f, .w = -0.33f};
        auto request = engine::MatrixStateBit::inverse_transposed;
        engine::update_matrix_state(request);
        auto const parameters = engine::MatrixState::current()->inverse_model_view_transposed * ground_plane;
        occlusion_buffer.coverage_buffer->render(context, &view->resolved_linear_depth_texture, view_state, &parameters);
    }
    bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
    auto pass_flags = final_pass ? LitPassFlag::final_pass : LitPassFlag{};
    if (underwater != 0) {
        pass_flags |= LitPassFlag::underwater;
    }
    if (ambient_occlusion_rendered) {
        pass_flags |= LitPassFlag::ambient_occlusion;
    }
    auto const sun_shadows = shadows_available && pass_type < ViewPassType::water_refraction;
    if (sun_shadows) {
        pass_flags |= LitPassFlag::sun_shadows;
    }
    render_park_scene(context, park, view, view_state, lights, &pass_flags);
    if (pass_type == ViewPassType::main) {
        if ((render_flags & temporal_antialiasing_render_flag) != 0) {
            if (auto const* const settings = mutable_settings(); settings != nullptr) {
                auto const mode = settings->fsaa;
                if (mode == AntialiasingMode::smaa_temporal_2x || mode == AntialiasingMode::taa_and_smaa) {
                    resolve_temporal_antialiasing(context, view, view_state, mode == AntialiasingMode::taa_and_smaa, &setup->sample_index);
                    bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
                    if (saved.saved != 0) {
                        restore_projection(view_state, saved);
                        saved.saved = 0;
                        engine::Renderer::set_current_matrices(&view_state->projection, nullptr, engine::CurrentMatricesFlag{});
                    }
                }
            }
        }
        auto& eye_transformation = view_state->eye_index == 1 ? view->previous_view_second_eye : view->previous_view_first_eye;
        eye_transformation = view_state->view;
    }
    flush_pending_scene_objects(context);
    ASSERT(draw_tree_edit_objects() == nullptr);
    if (pass_type <= ViewPassType::water_refraction) {
        notify_pass_listeners(unordered_object_registry(), view_state);
    }
    if (engine::transparent_render_items_pending()) {
        if (scene_resolve_pending) {
            scene_resolve_pending = false;
            if (multisampled(view)) {
                resolve_multisampled_scene(context, view, view_state);
            }
        }
        this->context->render_light_volumes(context, view, viewport);
        bind_without_clear(context, view->linear_depth_frame_buffer.get(), rectangle);
        view->bind_light_volume_depth(viewport);
        engine::render_queue_flush_range(context, 0, 0, 0);
        scene_resolve_pending = false;
        if (multisampled(view)) {
            resolve_multisampled_scene(context, view, view_state);
        }
        bind_without_clear(context, view->forward_frame_buffer.get(), rectangle);
        view->bind_light_volume_color(viewport);
    } else {
        view->bind_resolved_depth(viewport);
    }
    if (sun_shadows) {
        engine::render_target_attachment_bits |= engine::RenderTargetAttachmentBit::sun_shadows;
    }
    if (renders_water != 0) {
        auto camera_under_water = render_water_flags().camera_under_water;
        if (pass_type == ViewPassType::water_reflection || (camera_under_water && !secondary_pass)) {
            terrain->render_water_surface(context, view_state, false, pass_type == ViewPassType::water_reflection);
            camera_under_water = render_water_flags().camera_under_water;
        }
        if (camera_under_water && !secondary_pass && (view_state->render_layer_mask & WATER_RENDER_LAYER) != 0 && terrain->water_visible) {
            engine::flush_render_queue(context);
            context->insert_marker("WaterBelow");
            auto const attachment_bits = engine::render_target_attachment_bits;
            auto const pushes_depth_state = engine::engine_option(engine::EngineOption::water_cutout);
            std::array<engine::Vector4<float>, 3> depth_state;
            if (pushes_depth_state) {
                engine::compute_water_depth_state(&depth_state);
                engine::push_water_depth_state(&depth_state);
            }
            engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->light_shafts_texture);
            terrain->render_water_below(view_state, true);
            engine::flush_render_queue(context);
            if (pushes_depth_state && !has_flag(attachment_bits, engine::RenderTargetAttachmentBit::ground_fog)) {
                engine::pop_water_depth_state();
            }
            engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
        }
    }
    if (pass_type == ViewPassType::main && head_mounted) {
        if (has_flag(view_state->flags, ViewStateFlag::gui)) {
            render_scene_overlays(context, view_state, setup);
            if (has_flag(view_state->flags, ViewStateFlag::gui)) {
                render_gui_layer(context, setup, first_eye, true);
            }
        }
        if (head_mounted_main_menu != nullptr) {
            render_head_mounted_menu(head_mounted_main_menu.get(), setup);
        }
    }
    engine::flush_render_queue(context);
    engine::flush_render_queue_layers(context);
    if (pass_type == ViewPassType::water_reflection) {
        view_state->clear_plane(WATER_CLIP_PLANE_INDEX);
        engine::clear_clip_plane();
        engine::render_target_attachment_bits &= ~engine::RenderTargetAttachmentBit::sun_shadows;
        engine::disable_fog();
    } else if (pass_type == ViewPassType::water_refraction) {
        view_state->clear_plane(WATER_CLIP_PLANE_INDEX);
        engine::clear_clip_plane();
        view_state->occlusion_state = nullptr;
        if (render_water_flags().water_surface_visible) {
            view_state->render_layer_mask = saved_layer_mask;
        }
        engine::disable_fog();
    } else {
        engine::set_engine_option(engine::EngineOption::water_cutout, false);
        if (engine::RenderOptions::instance().water_reflection) {
            view_state->clear_plane(WATER_CLIP_PLANE_INDEX);
        }
        view_state->occlusion_state = nullptr;
        engine::render_target_attachment_bits &= ~engine::RenderTargetAttachmentBit::sun_shadows;
        engine::disable_fog();
        if (pass_type != ViewPassType::main) {
            resolve_scene_to_postfx(context, view, view_state);
        } else {
            if ((render_flags & overlay_render_flag) != 0 && main_view.get() == view && view_state->eye_index == 0) {
                this->context->occlusion_queries.render_halo_occlusion_queries(context, view_state, engine::engine_time().mode == engine::TimeServiceMode::running);
            }
            if (auto* const editor = editor_instance.get(); editor != nullptr) {
                editor->render_overlay(context, view_state);
            }
            if (occluder_overlay_enabled() && (render_flags & occluder_overlay_disabled_render_flag) == 0) {
                auto* const previous = view_state->occlusion_state;
                view_state->occlusion_state = occlusion_buffer.occlusion.get();
                render_occluder_overlay(context, view_state);
                view_state->occlusion_state = previous;
            }
            if ((view_state->render_layer_mask & 0x6) != 0 && (render_flags & overlay_render_flag) != 0) {
                if (auto* const listener = this->context->park_loaded_listener.get(); listener != nullptr) {
                    listener->render_light_effects(has_sky_fog ? fog_density : 0.0f, context, park, view, view_state, this);
                }
            }
            if (!ordered_object_registry().empty()) {
                context->insert_marker("onPostRenderPass: ClearZ for Overlay");
                clear(context, CLEAR_DEPTH_AND_STENCIL, 0);
                for (auto const& object : ordered_object_registry()) {
                    engine::GameObject* const listener = object.get();
                    auto const index = listener->select_level_of_detail(*view_state);
                    if (index != -1) {
                        listener->render(view_state, index);
                    }
                }
            }
            if ((render_flags & overlay_render_flag) != 0) {
                render_sun_effects(context, park, view_state);
            }
            if (!head_mounted && has_flag(view_state->flags, ViewStateFlag::gui)) {
                render_scene_overlays(context, view_state, setup);
            }
            resolve_scene_to_postfx(context, view, view_state);
            if ((render_flags & hdr_render_flag) != 0 && hdr_helper != nullptr && main_view.get() == view && view_state->eye_index == 0) {
                engine::update_hdr_exposure(hdr_helper.get());
                engine::render_hdr(hdr_helper.get(), context, view, viewport);
            }
            if (auto* const post_effects = view->ambient_occlusion.get(); post_effects != nullptr) {
                auto effects = post_effect_flags(render_flags, head_mounted);
                auto applies = effects != 0;
                if ((render_flags & bloom_render_flag) != 0 && engine::RenderOptions::instance().bloom) {
                    effects |= 0x2;
                    applies = true;
                }
                if (applies) {
                    engine::PostEffectFlags const flags = {.effects = effects, .blend_weight_shader_type = 0};
                    post_effects->render_post_effects(context, view, view_state, &flags, &engine::ChromaticAberration::instance());
                }
            }
            if (!head_mounted) {
                view->bind_postfx_target(context, viewport, {});
                if (has_flag(view_state->flags, ViewStateFlag::gui) && !(view == main_view.get() && gui_drawn_after_present())) {
                    render_gui_layer(context, setup, first_eye, false);
                }
            }
        }
    }
    view->end_render();
    if (saved.saved != 0) {
        restore_projection(view_state, saved);
    }
}

void Main::render_terrain_pass(RendererContext* context, Park* park, ViewState* view_state, bool depth_pass, MainView* view) {
    auto const layer_mask = view_state->render_layer_mask;
    if (depth_pass) {
        auto& scene_render_flag = edit_objects_rendered();
        auto const saved_flag = scene_render_flag;
        scene_render_flag = false;
        engine::render_view_scene(context, view_state, false);
        scene_render_flag = saved_flag;
        ASSERT(layer_mask == view_state->render_layer_mask);
    } else {
        engine::render_view_scene(context, view_state, false);
        ASSERT(layer_mask == view_state->render_layer_mask);
        if ((layer_mask & 0x40000) != 0) {
            park->paths->render(context, view_state);
        }
    }
    if (view_state->pass_type == ViewPassType::main) {
        auto* const terrain = park->terrain.get();
        if (terrain != nullptr && (layer_mask & 0x4000) != 0) {
            context->insert_marker("Auto-Plants");
            terrain->render_plants(*view_state);
        }
        if (terrain != nullptr && !render_water_flags().camera_under_water && (layer_mask & WATER_RENDER_LAYER) != 0 &&
            terrain->water_visible) {
            engine::flush_render_queue(context);
            engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->light_shafts_texture);
            context->insert_marker("WaterAbove");
            terrain->render_water_below(view_state, false);
        }
    }
    engine::flush_render_queue(context);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 1);
}

namespace {
constexpr float EDGE_FADE_START = 0.3f;
constexpr float EDGE_FADE_END = 0.7f;
constexpr auto light_shafts_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;
constexpr std::uint32_t sun_shafts_render_flag = 0x400;
constexpr std::int32_t LIGHT_SHAFTS_SECOND_TEXTURE_SLOT = 0x30;
constexpr std::int32_t LIGHT_SHAFTS_EDGE_TEXTURE_COUNT = 1;
constexpr std::int32_t LIGHT_SHAFTS_COMPOSITE_TEXTURE_COUNT = 2;
}

void ParkLoadedListener::render_light_shafts_pass(engine::RendererContext* context, std::int32_t pass, std::shared_ptr<engine::Texture> const* texture,
                                                  engine::gui::Rect const* viewport, engine::gui::Rect const* rectangle,
                                                  engine::Vector4<float> const* source_parameters, engine::Vector4<float> const* color) {
    auto* const shader = god_ray_shaders[pass].get();
    if (shader == nullptr) {
        return;
    }
    auto const draw_flags = light_shafts_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, shader, &draw_flags);
    ASSERT(draw != nullptr);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, *texture);
    auto& parameters = engine::mutable_program_environment_parameters();
    parameters[0] = *source_parameters;
    parameters[1] = *color;
    auto const& source_size = (*texture)->size;
    draw->draw_fullscreen_triangle(rectangle->size(), {.width = source_size.width, .height = source_size.height}, viewport);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, LIGHT_SHAFTS_EDGE_TEXTURE_COUNT);
}

void ParkLoadedListener::render_light_shafts_edges(engine::RendererContext* context, engine::MainView* view) {
    if (compute_edge_texture_shader == nullptr) {
        return;
    }
    auto* const target = view->light_shafts_frame_buffer.get();
    engine::gui::Size const target_size = {.width = target->width, .height = target->height};
    ViewportRectangle const target_rectangle = {.x = 0, .y = 0, .width = target->width, .height = target->height};
    auto const clear_buffers = RenderTargetClear::color;
    context->set_render_target(target, &target_rectangle, &clear_buffers);
    auto const draw_flags = light_shafts_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, compute_edge_texture_shader.get(), &draw_flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->ambient_occlusion->down_sampled_texture);
    auto const width = static_cast<float>(target->width);
    auto const height = static_cast<float>(target->height);
    engine::mutable_program_environment_parameters()[0] = {.x = -1.0f / width, .y = 1.0f / width, .z = -1.0f / height, .w = 1.0f / height};
    auto const* const down_sampled = view->ambient_occlusion->down_sampled_texture.get();
    engine::gui::Rect const source_rectangle = {.x = 0, .y = 0, .width = down_sampled->size.width, .height = down_sampled->size.height};
    draw->draw_fullscreen_triangle(target_size, source_rectangle.size(), &source_rectangle);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, LIGHT_SHAFTS_EDGE_TEXTURE_COUNT);
}

void ParkLoadedListener::render_light_shafts_composite(engine::RendererContext* context, engine::MainView* view, engine::gui::Rect const* rectangle,
                                                       engine::gui::Rect const* viewport) {
    auto* const shader = blend_over_main_shader.get();
    if (shader == nullptr) {
        return;
    }
    auto const draw_flags = light_shafts_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, shader, &draw_flags);
    engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->ambient_occlusion->down_sampled_texture);
    engine::set_global_texture(LIGHT_SHAFTS_SECOND_TEXTURE_SLOT, view->light_shafts_texture);
    auto const texture_size = view->light_shafts_texture->size;
    draw->draw_fullscreen_triangle(viewport->size(), {.width = texture_size.width, .height = texture_size.height}, rectangle);
    engine::end_dynamic_draw(draw);
    engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, LIGHT_SHAFTS_COMPOSITE_TEXTURE_COUNT);
}

void ParkLoadedListener::render_sun_shafts(RendererContext* context, Park* park, MainView* view, ViewState* view_state, Main* main,
                                           engine::gui::Rect& rectangle) {
    if (park->environment->sun_render == 0) {
        return;
    }
    auto opacity = 1.0f;
    if (auto const* const weather = park->weather.get(); weather != nullptr) {
        auto const clear_sky = 1.0f - weather->current_overcast_intensity;
        auto const limited = std::fmin(clear_sky, 1.0f);
        opacity = clear_sky > 0 ? limited : 0.0f;
        if (!(opacity > 0)) {
            return;
        }
    }
    if (occlusion_map_shader == nullptr) {
        return;
    }
    if (sun_light == nullptr) {
        return;
    }
    auto const target_index = view->postfx_next_index;
    auto* const target = view->postfx_frame_buffers[target_index].get();
    if (target == nullptr) {
        return;
    }
    auto const& target_texture = view->postfx_textures[target_index];
    if (target_texture == nullptr) {
        return;
    }
    auto const* const sun = sun_light;
    auto const distance = view_state->far * 0.99f;
    auto const scaled_z = distance * sun->direction.z;
    auto const sun_z = scaled_z + view_state->camera_position.z;
    auto const scaled_x = sun->direction.x * distance;
    auto const scaled_y = sun->direction.y * distance;
    auto const sun_x = scaled_x + view_state->camera_position.x;
    auto const sun_y = scaled_y + view_state->camera_position.y;
    engine::Vector3<float> const sun_position = {.x = sun_x, .y = sun_y, .z = sun_z};
    engine::Vector3<float> window;
    if (!view_state->project(sun_position, window)) {
        return;
    }
    main->resolve_multisampled_scene(context, view, view_state);
    auto const* const light = sun_light;
    engine::gui::Size const target_size = {.width = target->width, .height = target->height};
    auto const placed = engine::window_position_in_target(&target_size, &view_state->viewport, &window);
    auto const horizontal = (window.x - static_cast<float>(view_state->viewport.x)) / static_cast<float>(view_state->viewport.width);
    auto const viewport_height = static_cast<float>(view_state->viewport.height);
    auto const vertical = (window.y - static_cast<float>(view_state->viewport.y)) / viewport_height;
    if (horizontal < EDGE_FADE_START) {
        opacity = opacity * (horizontal / EDGE_FADE_START);
    } else if (horizontal > EDGE_FADE_END) {
        opacity = opacity * ((1.0f - horizontal) / EDGE_FADE_START);
    }
    if (vertical < EDGE_FADE_START) {
        opacity = (vertical / EDGE_FADE_START) * opacity;
    } else if (vertical > EDGE_FADE_END) {
        opacity = ((1.0f - vertical) / EDGE_FADE_START) * opacity;
    }
    auto const target_width = static_cast<float>(target_size.width);
    auto const target_height = static_cast<float>(target_size.height);
    auto const source_scale = target_height / viewport_height * 10.0f;
    engine::Vector4<float> const source_parameters = {.x = placed.x / target_width,
                                                    .y = placed.y / target_height,
                                                    .z = target_width / target_height * source_scale,
                                                    .w = source_scale};
    engine::Vector4<float> const color = {.x = light->color.x, .y = light->color.y, .z = light->color.z, .w = opacity};
    bind_without_clear(context, target, &view_state->viewport);
    auto const draw_flags = light_shafts_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, occlusion_map_shader.get(), &draw_flags);
    ASSERT(draw != nullptr);
    auto& parameters = engine::mutable_program_environment_parameters();
    parameters[0] = source_parameters;
    parameters[1] = color;
    draw->draw_fullscreen_triangle(view_state->viewport.size(), target_size, &view_state->viewport);
    engine::end_dynamic_draw(draw);
    auto* const down_sampled = view->ambient_occlusion->down_sampled_frame_buffer.get();
    auto* const edges = view->light_shafts_frame_buffer.get();
    ASSERT(down_sampled->width == edges->width && down_sampled->height == edges->height);
    auto const clear_buffers = RenderTargetClear::color;
    context->set_render_target(down_sampled, &rectangle, &clear_buffers);
    render_light_shafts_pass(context, 0, &view->postfx_textures[target_index], &view_state->viewport, &rectangle, &source_parameters, &color);
    render_light_shafts_edges(context, view);
    bind_without_clear(context, view->forward_frame_buffer.get(), &view_state->viewport);
    clear(context, CLEAR_DEPTH_AND_STENCIL, 0xff000000);
    render_light_shafts_composite(context, view, &rectangle, &view_state->viewport);
    render_light_shafts_pass(context, 1, &view->postfx_textures[target_index], &view_state->viewport, &view_state->viewport, &source_parameters,
                             &color);
}

void ParkLoadedListener::render_light_effects(float fog_density, RendererContext* context, Park* park, MainView* view, ViewState* view_state, Main* main) {
    if (!shaders_created) {
        return;
    }
    if (view->ambient_occlusion == nullptr) {
        return;
    }
    auto const bucketed = bucket_spot_lights(view_state);
    auto const sun_shafts = engine::RenderOptions::instance().sun_shafts && (view_state->render_flags & sun_shafts_render_flag) != 0;
    engine::gui::Rect rectangle;
    if (auto const* const down_sampled = view->ambient_occlusion->down_sampled_frame_buffer.get(); down_sampled != nullptr) {
        auto const down_width = down_sampled->width;
        auto const down_height = down_sampled->height;
        auto const* const forward = view->forward_frame_buffer.get();
        auto const forward_width = forward->width;
        auto const forward_height = forward->height;
        auto const& viewport = view_state->viewport;
        if (viewport.width == forward_width && viewport.height == forward_height && viewport.x == 0 && viewport.y == 0) {
            rectangle.width = down_width;
            rectangle.height = down_height;
        } else {
            auto const scale_x = static_cast<double>(down_width) / static_cast<double>(forward_width);
            auto const scale_y = static_cast<double>(down_height) / static_cast<double>(forward_height);
            rectangle.x = static_cast<std::int32_t>(std::floor(scale_x * static_cast<double>(viewport.x)));
            rectangle.y = static_cast<std::int32_t>(std::floor(scale_y * static_cast<double>(viewport.y)));
            rectangle.width = static_cast<std::int32_t>(std::ceil(scale_x * static_cast<double>(viewport.width)));
            rectangle.height = static_cast<std::int32_t>(std::ceil(scale_y * static_cast<double>(viewport.height)));
            if (rectangle.width + rectangle.x > down_width) {
                auto const remaining = down_width - rectangle.x;
                rectangle.width = remaining > 0 ? remaining : 0;
            }
            if (rectangle.height + rectangle.y > down_height) {
                auto const remaining = down_height - rectangle.y;
                rectangle.height = remaining > 0 ? remaining : 0;
            }
        }
    }
    if (sun_shafts) {
        render_sun_shafts(context, park, view, view_state, main, rectangle);
    }
    if (!bucketed) {
        return;
    }
    if ((rectangle.width | rectangle.height) == 0) {
        return;
    }
    main->resolve_multisampled_scene(context, view, view_state);
    auto* const down_sampled = view->ambient_occlusion->down_sampled_frame_buffer.get();
    auto* const edges = view->light_shafts_frame_buffer.get();
    ASSERT(down_sampled->width == edges->width && down_sampled->height == edges->height);
    bind_without_clear(context, down_sampled, &rectangle);
    clear(context, ClearBuffer::color, 0);
    ViewState view_state_copy(*view_state);
    view_state_copy.viewport = rectangle;
    render_spot_lights(context, &view_state_copy, 0, fog_density);
    render_light_shafts_edges(context, view);
    bind_without_clear(context, view->forward_frame_buffer.get(), &view_state->viewport);
    clear(context, CLEAR_DEPTH_AND_STENCIL, 0xff000000);
    if (auto* const shader = blend_over_main_shader.get(); shader != nullptr) {
        auto const draw_flags = light_shafts_draw_flags;
        auto* const draw = engine::begin_dynamic_draw(context, shader, &draw_flags);
        engine::set_global_texture(VIEW_INPUT_TEXTURE_SLOT, view->ambient_occlusion->down_sampled_texture);
        engine::set_global_texture(LIGHT_SHAFTS_SECOND_TEXTURE_SLOT, view->light_shafts_texture);
        auto const texture_size = view->light_shafts_texture->size;
        draw->draw_fullscreen_triangle(view_state->viewport.size(), {.width = texture_size.width, .height = texture_size.height}, &rectangle);
        engine::end_dynamic_draw(draw);
        engine::release_global_textures(VIEW_INPUT_TEXTURE_SLOT, 2);
    }
    render_spot_lights(context, view_state, 1, fog_density);
}

OcclusionCullingMode& software_occlusion_culling_mode() {
    static OcclusionCullingMode mode = OcclusionCullingMode::with_occluders;
    return mode;
}

bool occluder_overlay_enabled() {
    return false;
}

bool& edit_objects_rendered() {
    static bool enabled = true;
    return enabled;
}
}
