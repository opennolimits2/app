#include "engine/hdr_helper.hpp"

#include "engine/dynamic_draw.hpp"
#include "engine/engine_initialization.hpp"
#include "engine/exposure.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/job_state.hpp"
#include "engine/main_view.hpp"
#include "engine/program_environment.hpp"
#include "engine/projection.hpp"
#include "engine/render_state_shader.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/texture.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr auto luminance_draw_flags = engine::DynamicVertexFlag::position | engine::DynamicVertexFlag::first_texcoord_two;
constexpr std::int32_t LUMINANCE_INPUT_TEXTURE_SLOT = 0x2f;
constexpr std::int32_t LUMINANCE_SAMPLE_COUNT = 16;
constexpr float ZERO_COORDINATE_SCALE = 0.0f;
constexpr double LUMINANCE_WEIGHT_SCALE = 0.0625;
}

HDRHelper::HDRHelper() {
    reset();
}

void HDRHelper::reset() {
    luminance_queries_issued = 0;
    luminance_shader.reset();
    for (std::size_t index = 0; index < luminance_query_count; ++index) {
        luminance_queries[index].reset();
        luminance_query_results[index] = 0;
    }
    created = false;
    luminance_query_pending = false;
}

HDRHelper::~HDRHelper() {
    reset();
}

bool HDRHelper::create(JobState& job) {
    reset();
    auto* const renderer = Renderer::instance();
    for (auto& query : luminance_queries) {
        query = renderer->create_occlusion_query(QueryType::samples_passed);
    }
    if (create_render_state_shader(luminance_shader, job, "base:data/shaders/posteffects/hdrluminance_oq.nlrp",
                                                                         "HDRHelper: Failed to create render state")) {
        created = true;
        return true;
    }
    if (created) {
        return true;
    }
    reset();
    return created;
}

void update_hdr_exposure(HDRHelper* helper) {
    if (!helper->luminance_query_pending) {
        return;
    }
    if (!helper->created || automatic_exposure_iris() == 0) {
        return;
    }
    if (engine_time().poster_rendering) {
        return;
    }
    auto const slot = static_cast<std::int8_t>(helper->luminance_queries_issued);
    auto* const query = helper->luminance_queries[slot].get();
    if (query == nullptr) {
        return;
    }
    if (!query->fetch_result()) {
        return;
    }
    helper->luminance_query_pending = false;
    helper->luminance_query_results[slot] = query->result;
    std::uint64_t total = 0;
    double weighted = 0.0;
    for (std::size_t index = 0; index < HDRHelper::luminance_query_count; ++index) {
        auto const result = helper->luminance_query_results[index];
        total += result;
        auto const term = static_cast<double>(result) * (static_cast<double>(index) + 0.5);
        weighted = term * LUMINANCE_WEIGHT_SCALE + weighted;
    }
    if (total == 0) {
        return;
    }
    update_exposure_adaptation(weighted / static_cast<double>(total));
}

void render_hdr(HDRHelper* helper, RendererContext* context, MainView* view, gui::Rect const* viewport) {
    if (helper->luminance_query_pending) {
        return;
    }
    if (!helper->created || automatic_exposure_iris() == 0) {
        return;
    }
    if (engine_time().poster_rendering) {
        return;
    }
    auto const slot = static_cast<std::int8_t>(helper->luminance_queries_issued);
    auto* const query = helper->luminance_queries[slot].get();
    if (query == nullptr) {
        return;
    }
    auto half_viewport = *viewport;
    half_viewport.width = half_viewport.width / 2;
    half_viewport.height = half_viewport.height / 2;
    auto const half_width = static_cast<float>(half_viewport.width);
    auto const half_height = static_cast<float>(half_viewport.height);
    std::shared_ptr<Texture> const source = view->postfx_textures[view->postfx_current_index];
    auto* const renderer = context->renderer;
    Matrix4x4<float> saved_projection;
    engine::Renderer::current_projection_matrix(&saved_projection);
    Matrix4x3rm<float> saved_view;
    auto saved_similarity = false;
    engine::Renderer::current_view_matrix(&saved_view, &saved_similarity);
    Matrix4x3rm<float> half_texel_view;
    renderer->half_texel_view_matrix(&half_texel_view);
    auto* const target = view->postfx_frame_buffers[view->postfx_next_index].get();
    RenderTargetClear const clear_buffers{};
    context->set_render_target(target, &half_viewport, &clear_buffers);
    set_global_texture(LUMINANCE_INPUT_TEXTURE_SLOT, source);
    Matrix4x4<float> projection;
    set_orthographic_projection(projection, 0.0f, half_width, 0.0f, half_height, -1.0f, 1.0f);
    engine::Renderer::set_current_matrices(&projection, &half_texel_view, CurrentMatricesFlag::model_view_is_similarity);
    auto const flags = luminance_draw_flags;
    auto* const draw = begin_dynamic_draw(context, helper->luminance_shader.get(), &flags);
    auto const index = static_cast<std::int32_t>(slot);
    auto const lower_bound = static_cast<float>(static_cast<double>(index) * LUMINANCE_WEIGHT_SCALE);
    auto const next_bound = static_cast<float>(static_cast<double>(index + 1) * LUMINANCE_WEIGHT_SCALE) - 1.0e-5f;
    auto& parameter = mutable_program_environment_parameters()[0];
    parameter.x = index == 0 ? -10000.0f : lower_bound;
    parameter.y = index == LUMINANCE_SAMPLE_COUNT - 1 ? 10000.0f : next_bound;
    parameter.z = 0;
    parameter.w = 0;
    query->begin();
    auto const* const texture = source.get();
    auto const texture_height = texture->size.height;
    auto const viewport_x = static_cast<float>(viewport->x);
    auto const viewport_width = static_cast<float>(viewport->width);
    float first_numerator = 0;
    float second_numerator = 0;
    if (RendererStaticFlags::instance().texture_origin_upper_left) {
        auto const flipped = static_cast<float>(texture_height - (viewport->height + viewport->y));
        auto const height = static_cast<float>(viewport->height);
        second_numerator = height * ZERO_COORDINATE_SCALE + flipped;
        first_numerator = height + flipped;
    } else {
        auto const bottom = static_cast<float>(viewport->y);
        auto const height = static_cast<float>(viewport->height);
        first_numerator = height * ZERO_COORDINATE_SCALE + bottom;
        second_numerator = bottom + height;
    }
    auto const inverse_width = 1.0f / static_cast<float>(texture->size.width);
    auto const inverse_height = 1.0f / static_cast<float>(texture_height);
    draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
    auto const left = inverse_width * (viewport_width * ZERO_COORDINATE_SCALE + viewport_x);
    auto const first_v = inverse_height * first_numerator;
    auto const third_and_fourth = Vector2<float>{.x = 0.0f, .y = 1.0f};
    draw->first_texcoord = {left, first_v, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(0.0f, 0.0f, 0.0f);
    auto const right = inverse_width * (viewport_x + viewport_width);
    draw->first_texcoord = {right, first_v, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(half_width, 0.0f, 0.0f);
    auto const second_v = inverse_height * second_numerator;
    draw->first_texcoord = {left, second_v, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(0.0f, half_height, 0.0f);
    draw->first_texcoord = {right, second_v, third_and_fourth.x, third_and_fourth.y};
    draw->vertex(half_width, half_height, 0.0f);
    draw->end_primitives();
    end_dynamic_draw(draw);
    query->end();
    release_global_textures(LUMINANCE_INPUT_TEXTURE_SLOT, 1);
    engine::Renderer::set_current_matrices(&saved_projection, &saved_view, saved_similarity ? CurrentMatricesFlag::model_view_is_similarity : CurrentMatricesFlag{});
    auto const issued = helper->luminance_queries_issued;
    helper->luminance_queries_issued = issued + 1 == LUMINANCE_SAMPLE_COUNT ? 0 : issued + 1;
    helper->luminance_query_pending = true;
}
}
