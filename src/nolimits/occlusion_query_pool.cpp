#include "nolimits/occlusion_query_pool.hpp"

#include "engine/allege.hpp"
#include "engine/dynamic_draw.hpp"
#include "engine/engine.hpp"
#include "engine/file_path.hpp"
#include "engine/frustum.hpp"
#include "engine/gui/gui_initialization.hpp"
#include "engine/inverse_square_root.hpp"
#include "engine/job_state.hpp"
#include "engine/light.hpp"
#include "engine/material.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_target_attachment_bit.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_static_flags.hpp"
#include "engine/shader_defines.hpp"
#include "engine/shader_program.hpp"
#include "engine/view_state.hpp"
#include "nolimits/closer_halo_light.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/renderer_objects.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {
namespace {
constexpr auto occlusion_program_options = engine::ShaderProgramOption::no_fog | engine::ShaderProgramOption::no_shadow_receive |
                                           engine::ShaderProgramOption::no_shadow_cast | engine::ShaderProgramOption::no_depth_write |
                                           engine::ShaderProgramOption::linear_shading;

constexpr auto halo_draw_flags = engine::DynamicVertexFlag::position;

constexpr float HALO_PROJECTION_BIAS = -1.1f;

constexpr float HALO_LARGE_THRESHOLD = 1.1f;

void create_occlusion_shader(std::shared_ptr<engine::Shader>& target, engine::JobState& job) {
    auto const material = engine::Material::create();
    auto const program = engine::make_shader_program();
    program->render_path = engine::RenderPath::forward;
    program->options |= occlusion_program_options;
    program->color_write_mask = {};
    program->set_constant_color(1.0f, 1.0f, 1.0f);
    program->set_constant_alpha(1.0f);
    program->shader_core = "result = {0,1,0,0};\n";
    material->set_shader_program(program);
    engine::FilePath const path{};
    auto flags = engine::ShaderFlag::screen_space;
    target = engine::create_material_shader(job, material.get(), path, nullptr, &flags, 0);
}
}

OcclusionQueryPool::~OcclusionQueryPool() {
    occlusion_shader.reset();
}

void OcclusionQueryPool::release_renderer_objects() {
    occlusion_shader.reset();
    for (std::size_t slot = 0; slot < SLOT_COUNT; ++slot) {
        halo_lights[slot].clear();
        for (auto& query : halo_queries[slot]) {
            query.reset();
        }
    }
    current_slot = 0;
}

void OcclusionQueryPool::create_renderer_objects(engine::JobState& job) {
    release_renderer_objects();
    create_occlusion_shader(occlusion_shader, job);
    auto* const renderer = engine::Renderer::instance();
    for (auto& queries : halo_queries) {
        for (auto& query : queries) {
            query = renderer->create_occlusion_query(engine::QueryType::samples_passed);
        }
    }
}

void OcclusionQueryPool::collect_halo_lights(engine::ViewState const* view_state) {
    auto& lights = halo_lights[static_cast<std::int32_t>(current_slot)];
    lights.clear();
    auto const& candidates = engine::light_entity_lists()[0];
    for (auto const& entry : candidates) {
        auto* const light = entry.get();
        if (!light->directional || !light->halo_enabled || (light->type != engine::LightType::point && light->type != engine::LightType::spot)) {
            light->halo_visibility = 0;
            continue;
        }
        if (light->color.x == 0 && light->color.y == 0 && light->color.z == 0) {
            light->halo_visibility = 0;
            continue;
        }
        if (!engine::frustum_contains_point(&light->direction, &view_state->frustum)) {
            light->halo_visibility = 0;
            continue;
        }
        auto const delta_x = light->direction.x - view_state->camera_position.x;
        auto const delta_y = light->direction.y - view_state->camera_position.y;
        auto const delta_z = light->direction.z - view_state->camera_position.z;
        auto const delta_y_squared = delta_y * delta_y;
        auto const planar = delta_x * delta_x + delta_y_squared;
        auto const squared_distance = delta_z * delta_z + planar;
        if (squared_distance > 90000.0f) {
            light->halo_visibility = 0;
            continue;
        }
        auto& candidate = lights.emplace_back();
        candidate.light = engine::IntrusivePointer<engine::RefObject>::retained(light);
        candidate.squared_distance = squared_distance;
        candidate.halo_index = -1;
    }
    auto* const first = lights.data();
    auto* const last = first + lights.size();
    auto const count = lights.size();
    if (count <= MAXIMUM_HALOS) {
        return;
    }
    std::sort(first, last, CloserHaloLight{});
    for (auto* candidate = first + MAXIMUM_HALOS; candidate != last; ++candidate) {
        static_cast<engine::LightEntity*>(candidate->light.get())->halo_visibility = 0;
    }
    while (lights.size() != MAXIMUM_HALOS) {
        lights.pop_back();
    }
}

void OcclusionQueryPool::render_halo_tests(engine::RendererContext* context, engine::ViewState const* view_state) {
    auto const slot = static_cast<std::int32_t>(current_slot);
    auto& lights = halo_lights[slot];
    if (lights.empty()) {
        return;
    }
    ASSERT(lights.size() <= MAXIMUM_HALOS);
    auto const view_projection = view_state->view_projection();
    auto const viewport_width = view_state->viewport.width;
    auto const viewport_height = view_state->viewport.height;
    engine::Vector3<float> up;
    engine::Vector3<float> right;
    view_state->up_and_right(up, right);
    ASSERT(engine::frame_buffer_usage(engine::render_target_attachment_bits) == engine::FrameBufferUsage::forward);
    context->insert_marker("Render Halo Occlusion Tests");
    auto const draw_flags = halo_draw_flags;
    auto* const draw = engine::begin_dynamic_draw(context, occlusion_shader.get(), &draw_flags);
    auto* const end = lights.data() + lights.size();
    auto const half_width = static_cast<float>(viewport_width) * 0.5f;
    auto const half_height = static_cast<float>(viewport_height) * 0.5f;
    auto const sum_x = right.x + up.x;
    auto const sum_y = right.y + up.y;
    auto const sum_z = right.z + up.z;
    auto const difference_x = right.x - up.x;
    auto const difference_y = right.y - up.y;
    auto const difference_z = right.z - up.z;
    auto const& queries = halo_queries[static_cast<std::int32_t>(current_slot)];
    std::int32_t index = 0;
    for (auto* candidate = lights.data(); candidate != end; ++candidate, ++index) {
        auto* const query = queries[index].get();
        if (query == nullptr) {
            continue;
        }
        auto* const light = static_cast<engine::LightEntity*>(candidate->light.get());
        auto const size = light->halo_size * 0.05f;
        auto const offset_z = sum_z * size;
        auto const delta_z = view_state->camera_position.z - light->direction.z;
        auto const delta_x = view_state->camera_position.x - light->direction.x;
        auto const delta_y = view_state->camera_position.y - light->direction.y;
        auto const delta_y_squared = delta_y * delta_y;
        auto const planar = delta_x * delta_x + delta_y_squared;
        auto const inverse_length = engine::fast_inverse_square_root(delta_z * delta_z + planar);
        auto const toward_x = delta_x * inverse_length;
        auto const toward_y = delta_y * inverse_length;
        auto const toward_z = delta_z * inverse_length;
        auto const shifted_x = toward_x * light->camera_pull_distance;
        auto const shifted_y = toward_y * light->camera_pull_distance;
        auto const shifted_z = light->camera_pull_distance * toward_z;
        std::array<float, 3> const center = {light->direction.x + shifted_x, light->direction.y + shifted_y, light->direction.z + shifted_z};
        auto const scaled_sum_x = sum_x * size;
        auto const scaled_sum_y = sum_y * size;
        engine::Vector4<float> const first_corner = {.x = scaled_sum_x + center[0], .y = scaled_sum_y + center[1], .z = offset_z + center[2], .w = 1.0f};
        engine::Vector4<float> const second_corner = {.x = center[0] - scaled_sum_x, .y = center[1] - scaled_sum_y, .z = center[2] - offset_z, .w = 1.0f};
        auto const first_clip = view_projection * first_corner;
        auto const second_clip = view_projection * second_corner;
        if (first_clip.w == 0 || second_clip.w == 0) {
            continue;
        }
        auto const first_x = first_clip.x / first_clip.w;
        auto const first_y = first_clip.y / first_clip.w;
        auto const second_x = second_clip.x / second_clip.w;
        auto const width_difference = first_x - second_x;
        auto const projected_width = width_difference * half_width + HALO_PROJECTION_BIAS;
        auto const second_y = second_clip.y / second_clip.w;
        auto const height_difference = first_y - second_y;
        auto const projected_height = height_difference * half_height + HALO_PROJECTION_BIAS;
        candidate->halo_index = index;
        query->begin();
        if (!(projected_width <= HALO_LARGE_THRESHOLD) && !(projected_height <= HALO_LARGE_THRESHOLD)) {
            auto const extent_x = difference_x * size;
            auto const extent_y = difference_y * size;
            auto const extent_z = difference_z * size;
            candidate->sample_area = projected_width * projected_height;
            draw->begin_primitives(engine::DynamicPrimitiveType::triangle_strip);
            draw->vertex_at(&first_corner.x);
            std::array<float, 3> const lower = {center[0] - extent_x, center[1] - extent_y, center[2] - extent_z};
            draw->vertex_at(lower.data());
            std::array<float, 3> const upper = {extent_x + center[0], extent_y + center[1], extent_z + center[2]};
            draw->vertex_at(upper.data());
            draw->vertex_at(&second_corner.x);
        } else {
            candidate->sample_area = 1.0f;
            draw->begin_primitives(engine::DynamicPrimitiveType::points);
            draw->vertex_at(center.data());
        }
        draw->end_primitives();
        query->end();
    }
    if (draw != nullptr) {
        engine::end_dynamic_draw(draw);
    }
}

void OcclusionQueryPool::render_halo_occlusion_queries(engine::RendererContext* context, engine::ViewState* view_state, bool running) {
    if (!running) {
        for (auto& lights : halo_lights) {
            lights.clear();
        }
        return;
    }
    auto const slot = static_cast<std::int32_t>(current_slot);
    auto& lights = halo_lights[slot];
    auto* const end = lights.data() + lights.size();
    for (auto* candidate = lights.data(); candidate != end; ++candidate) {
        if (candidate->halo_index == -1) {
            continue;
        }
        auto* const query = halo_queries[slot][candidate->halo_index].get();
        if (!query->fetch_result()) {
            return;
        }
        float visibility = 0;
        if (query->result != 0) {
            auto const ratio = static_cast<double>(query->result) / static_cast<double>(candidate->sample_area);
            auto const limited = std::fmin(ratio, 1.0);
            visibility = static_cast<float>(ratio > 0 ? limited : 0.0);
        }
        static_cast<engine::LightEntity*>(candidate->light.get())->halo_visibility = visibility;
        candidate->halo_index = -1;
    }
    collect_halo_lights(view_state);
    render_halo_tests(context, view_state);
    auto const next_slot = current_slot + 1;
    current_slot = next_slot == OcclusionQueryPool::SLOT_COUNT ? 0 : next_slot;
}
}
