#include "engine/water_render_helper.hpp"

#include "engine/chromatic_aberration.hpp"
#include "engine/engine_option.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/job_state.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/main_view.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/view_level_of_detail.hpp"
#include "engine/view_state.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>

namespace engine {
namespace {
constexpr std::int32_t MAXIMUM_VIEW_SIZE = 0x200;
constexpr std::uint16_t reflection_view_flags = 0x38;
constexpr std::uint16_t refraction_view_flags = 0x1e;
constexpr std::int32_t REFLECTION_DEPTH_SLOT = 2;
constexpr std::uint8_t REFRACTION_MATRIX_PROPERTIES = 4;

void apply_level_of_detail(ViewState& view_state, ViewLevelOfDetail const& level_of_detail) {
    view_state.level_of_detail_distance_bias = level_of_detail.distance_bias;
    view_state.level_of_detail_distance_scale = level_of_detail.distance_scale;
    view_state.level_of_detail_position = level_of_detail.position;
    view_state.view_direction = level_of_detail.view_direction;
}

void set_viewport_to_view_size(ViewState& view_state, gui::Size const& size) {
    view_state.viewport = {.x = 0, .y = 0, .width = size.width, .height = size.height};
}

}

std::int32_t WaterRenderHelper::water_view_side() {
    std::int32_t maximum_size = 0;
    Renderer::instance()->get_integer(RendererInteger::maximum_texture_size, &maximum_size);
    return maximum_size < MAXIMUM_VIEW_SIZE ? maximum_size : MAXIMUM_VIEW_SIZE;
}

std::unique_ptr<MainView> WaterRenderHelper::create_water_view(JobState& job, std::int32_t side, std::uint16_t flags) {
    gui::Size const size = {.width = side, .height = side};
    return create_g_buffer(job, size, size, 0, &flags);
}

WaterRenderHelper::WaterRenderHelper() {
    Vector3<float> const first = {.x = -1.0f, .y = 0.0f, .z = 1.0f};
    Vector3<float> const second = {.x = 1.0f, .y = 0.0f, .z = 1.0f};
    Vector3<float> const third = {.x = 1.0f, .y = 0.0f, .z = -1.0f};
    auto& result = plane_matrix;
    auto const first_edge = second - first;
    auto const second_edge = third - second;
    result = Matrix4x3rm<float>::identity();
    auto transformation = Matrix4x3rm<float>::identity();
    auto const yaw = std::atan2(-first_edge.x, -first_edge.z);
    result.rotate_globally_around_y(yaw);
    transformation.rotate_globally_around_y(-yaw);
    Vector3<float> rotated;
    transform_point_matrix4x3rm(transformation, first_edge, rotated);
    auto const pitch = std::atan2(rotated.y, -rotated.z);
    result.rotate_globally_around_x(pitch);
    transformation.rotate_globally_around_x(-pitch);
    transform_point_matrix4x3rm(transformation, second_edge, rotated);
    auto const roll = std::atan2(-rotated.x, rotated.y);
    result.rotate_globally_around_z(roll);
    transformation.rotate_globally_around_z(-roll);
    result.translate_locally(-first.x, -first.y, -first.z);
    auto inverse = result;
    auto const copy = result;
    copy.invert_similarity_into(inverse);
    result.scale_globally(-1.0f, 1.0f, 1.0f);
    result = inverse * result;
}

bool WaterRenderHelper::create_reflection_view() {
    if (reflection_enabled) {
        return true;
    }
    auto const side = water_view_side();
    JobState job;
    reflection_view = create_water_view(job, side, reflection_view_flags);
    if (reflection_view != nullptr) {
        reflection_enabled = true;
        set_global_texture(0, reflection_view->scene_color_texture);
        set_global_texture(REFLECTION_DEPTH_SLOT, reflection_view->resolved_linear_depth_texture);
    }
    return reflection_enabled;
}

bool WaterRenderHelper::create_refraction_view() {
    if (refraction_enabled) {
        return true;
    }
    auto const side = water_view_side();
    JobState job;
    refraction_view = create_water_view(job, side, refraction_view_flags);
    if (refraction_view != nullptr) {
        refraction_enabled = true;
        set_global_texture(1, refraction_view->scene_color_texture);
    }
    return refraction_enabled;
}

bool WaterRenderHelper::view_visible(ViewState const* view_state) {
    viewport = view_state->viewport;
    level_of_detail = {.distance_bias = view_state->level_of_detail_distance_bias,
                       .distance_scale = view_state->level_of_detail_distance_scale,
                       .position = view_state->level_of_detail_position,
                       .view_direction = view_state->view_direction};
    if (viewport.width < 1) {
        return false;
    }
    return viewport.height > 0;
}

void WaterRenderHelper::finish_views(ViewState* view_state) {
    view_state->viewport = viewport;
    apply_level_of_detail(*view_state, level_of_detail);
}

void WaterRenderHelper::begin_reflection(ViewState* view_state, bool) {
    release_global_textures(0, 1);
    release_global_textures(REFLECTION_DEPTH_SLOT, 1);
    set_viewport_to_view_size(*view_state, reflection_view->size);
}

void WaterRenderHelper::end_reflection() {
    set_global_texture(0, reflection_view->scene_color_texture);
    set_global_texture(REFLECTION_DEPTH_SLOT, reflection_view->resolved_linear_depth_texture);
}

void WaterRenderHelper::begin_refraction(RendererContext* context, ViewState* view_state, bool) {
    release_global_textures(1, 1);
    identity_matrix = view_state->view;
    std::uint8_t const similarity = has_flag(view_state->flags, ViewStateFlag::similarity) ? 1 : 0;
    saved_view_mirrored = similarity;
    auto const properties = static_cast<std::uint8_t>(REFRACTION_MATRIX_PROPERTIES | similarity);
    auto const reflected = identity_matrix * plane_matrix;
    view_state->set_view(reflected, properties);
    context->set_front_face_clockwise(true);
    Renderer::set_current_matrices(nullptr, &view_state->view,
                         saved_view_mirrored != 0 ? CurrentMatricesFlag::camera_relative | CurrentMatricesFlag::model_view_is_similarity
                                                  : CurrentMatricesFlag::camera_relative);
    set_viewport_to_view_size(*view_state, refraction_view->size);
    view_state->level_of_detail_distance_bias = level_of_detail.distance_bias;
    view_state->level_of_detail_distance_scale = level_of_detail.distance_scale * ChromaticAberration::instance().scale;
}

void WaterRenderHelper::end_refraction(RendererContext* context, ViewState* view_state) {
    context->set_front_face_clockwise(false);
    view_state->set_view(identity_matrix, saved_view_mirrored);
    apply_level_of_detail(*view_state, level_of_detail);
    Renderer::set_current_matrices(nullptr, &identity_matrix, saved_view_mirrored != 0 ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    set_global_texture(1, refraction_view->scene_color_texture);
}

void WaterRenderHelper::set_reflection_view(ViewState* view_state) {
    auto const* const refraction = refraction_view.get();
    auto const size = refraction != nullptr ? refraction->size : gui::Size{};
    auto const similarity = has_flag(view_state->flags, ViewStateFlag::similarity);
    auto const properties = static_cast<std::uint8_t>(REFRACTION_MATRIX_PROPERTIES + (similarity ? 1 : 0));
    auto const reflected = view_state->view * plane_matrix;
    view_state->set_view(reflected, properties);
    set_viewport_to_view_size(*view_state, size);
}

WaterRenderHelper::~WaterRenderHelper() {
    if (reflection_enabled) {
        reflection_view.reset();
        release_global_textures(2, 1);
        release_global_textures(0, 1);
        reflection_enabled = false;
    }
    if (refraction_enabled) {
        refraction_view.reset();
        release_global_textures(1, 1);
        refraction_enabled = false;
    }
    reflection_view.reset();
    refraction_view.reset();
}
}
