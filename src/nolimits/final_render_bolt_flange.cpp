#include "nolimits/final_render_bolt_or_nut.hpp"

#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render.hpp"

#include <cmath>
#include <cstdint>
#include <memory>

namespace nolimits {

namespace {

constexpr std::uint32_t plate_cap_flags = 0x20c;
constexpr std::uint32_t plate_underside_flags = 0x204;
constexpr std::uint32_t plate_rim_flags = 0x20;

engine::Matrix4x3rm<float> plate_frame(float x, float y, float z) {
    return {.rows = {{{1.0f, 0.0f, 0.0f, x}, {0.0f, 1.0f, 0.0f, y}, {0.0f, 0.0f, 1.0f, z}}}};
}

CircleSetup plate_setup(std::uint32_t flags, engine::Vector2<float> texture_scale) {
    return {.flags = flags,
            .first_plane_normal = {.x = 0.0f, .y = 0.0f, .z = 1.0f},
            .second_plane_normal = {.x = 0.0f, .y = 0.0f, .z = 1.0f},
            .center_offset = {.x = 0.0f, .y = 0.0f},
            .end_angle = 0.0f,
            .start_angle = 0.0f,
            .texture_offset = {.x = 0.0f, .y = 0.0f},
            .texture_scale = texture_scale,
            .texture_height_scale = 0.0f};
}

}

void add_random_bolt_mesh(CreationMeshBuilder* builder, engine::Vector3<float> const* position, std::int32_t is_nut, bool is_second_variant,
                          float spread) {
    engine::JobState job_state;
    auto const model = load_bolt_or_nut_model(&job_state, is_nut, is_second_variant);
    if (model.get() == nullptr) {
        return;
    }
    auto const rotation = random_bolt_matrix(builder->top_matrix(), position, spread);
    auto const previous = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    builder->push_matrix();
    builder->multiply(rotation);
    model.get()->append_model(builder);
    builder->pop_matrix();
    builder->normalizes_vectors = previous;
}

void build_bolt_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                       std::int32_t segments, std::int32_t count, engine::RefObject* material, std::int32_t is_nut,
                       BoltFlangeParameters const* parameters, float x, float y, float height, float radius, float inner_radius,
                       float sky_light_factor) {
    std::uint32_t const render_layers = !parameters->low_render_layer ? 0x10000u : 0x1000u;
    double standard_diameter;
    double wall_thickness;
    standard_tube_dimensions(radius + radius, standard_diameter, wall_thickness);
    if (parameters->overrides_diameter) {
        standard_diameter = static_cast<double>(parameters->diameter_override);
    }
    auto const height_double = static_cast<double>(height);
    auto const sunk_diameter = !parameters->sinks_into_tube ? 0.0 : standard_diameter;
    auto const plate_top = (standard_diameter + height_double) - sunk_diameter;
    auto const circle_segments = segments > 3 ? segments : 3;
    if (!parameters->skips_plate) {
        auto const plate_underside = (wall_thickness + height_double) - sunk_diameter;
        builder->set_default_material(material);
        auto const top_height = static_cast<float>(plate_top);
        auto const top_frame = plate_frame(x, y, top_height);
        auto const top_setup = plate_setup(plate_cap_flags, {.x = 1.0f, .y = 1.0f});
        auto first_vertex = builder->vertex_count();
        builder->add_circle(radius, top_frame, circle_segments, top_setup);
        builder->add_triangle_fan(first_vertex, circle_segments, false);
        auto const underside_height = static_cast<float>(plate_underside);
        auto const underside_frame = plate_frame(x, y, underside_height);
        auto const underside_setup = plate_setup(plate_underside_flags, {.x = 1.0f, .y = 1.0f});
        first_vertex = builder->vertex_count();
        builder->add_circle(radius, underside_frame, circle_segments, underside_setup);
        builder->add_triangle_fan(first_vertex, circle_segments, true);
        engine::Vector2<float> const rim_scale = {.x = 3.0f, .y = 1.0f};
        auto const top_rim_setup = plate_setup(plate_rim_flags, rim_scale);
        first_vertex = builder->vertex_count();
        builder->add_circle(radius, top_frame, circle_segments, top_rim_setup);
        auto underside_rim_setup = plate_setup(plate_rim_flags, rim_scale);
        underside_rim_setup.texture_offset.y = static_cast<float>((standard_diameter * 3.0) / (static_cast<double>(radius) * engine::radians(180.0)));
        builder->add_circle(radius, underside_frame, circle_segments, underside_rim_setup);
        for (std::int32_t index = 0; index != circle_segments; ++index) {
            auto const lower = first_vertex + index;
            auto const upper = first_vertex + circle_segments + index;
            builder->add_face(lower + 1, upper + 2, upper + 1, nullptr);
            builder->add_face(upper + 1, lower, lower + 1, nullptr);
        }
        builder->add_triangle_fan(first_vertex, circle_segments, true);
    }
    auto const span = radius - inner_radius;
    auto const default_bolt_size = span * 0.3f;
    auto const bolt_size = parameters->bolt_size > 0.0f ? parameters->bolt_size : default_bolt_size;
    if (count < 1) {
        builder->set_default_material(nullptr);
        return;
    }
    auto const ring_radius = span * 0.6f + inner_radius;
    auto const step = engine::radians(360.0) / static_cast<double>(count);
    auto const bolt_height = static_cast<float>(plate_top);
    auto const bolt_type = is_nut != 0 ? 3 : 1;
    auto const wedge_width = span * 0.92f + 0.01f;
    auto const wedge_depth = wedge_width * 2.1f;
    auto const wedge_length = wedge_width * 0.13f;
    auto const negative_step = -step;
    auto const wedge_offset = inner_radius + -0.01f;
    double index = 0.0;
    for (std::int32_t remaining = count; remaining != 0; --remaining) {
        auto const angle_offset = static_cast<float>(step * index);
        auto const raw_angle = parameters->start_angle + angle_offset;
        auto const angle = parameters->reversed == 0 ? raw_angle : -raw_angle;
        auto const sine = std::sin(angle);
        auto const cosine = std::cos(angle);
        auto const scaled_x = ring_radius * sine;
        auto const scaled_y = ring_radius * cosine;
        engine::Vector3<float> const position = {.x = scaled_x + x, .y = scaled_y + y, .z = bolt_height};
        if (parameters->places_bolts) {
            if (!target->receives_objects()) {
                add_random_bolt_mesh(builder, &position, is_nut, false, bolt_size);
            } else {
                auto const matrix = builder->current_matrix();
                auto const* const scale_source = matrix.is_identity() ? nullptr : &matrix;
                auto const rotation = random_bolt_matrix(scale_source, &position, bolt_size);
                auto const combined = matrix * rotation;
                std::uint32_t const layers = render_layers;
                target->spawn_bolt_or_nut(context, style, &combined, bolt_type, &layers, sky_light_factor);
            }
        }
        if (parameters->adds_wedge_heads) {
            auto wedge_frame = engine::Matrix4x3rm<float>::identity();
            wedge_frame.translate_locally(x, y, bolt_height);
            auto const step_direction = parameters->reversed == 0 ? step : negative_step;
            auto const wedge_angle = static_cast<float>(step_direction * 0.5 + static_cast<double>(angle));
            wedge_frame.rotate_locally_around_z(wedge_angle);
            wedge_frame.translate_locally(0.0f, wedge_offset, 0.0f);
            builder->push_matrix();
            builder->multiply(wedge_frame);
            builder->add_wedge(wedge_depth, wedge_width, wedge_length, material);
            builder->pop_matrix();
        }
        index += 1.0;
    }
    builder->set_default_material(nullptr);
}

void place_bolt_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                       std::int32_t segments, std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x,
                       float y, float height, float radius, float inner_radius, float sky_light_factor) {
    build_bolt_flange(context, builder, target, style, segments, count, material, 0, parameters, x, y, height, radius, inner_radius,
                      sky_light_factor);
}

void place_nut_flange(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                      std::int32_t segments, std::int32_t count, engine::RefObject* material, BoltFlangeParameters const* parameters, float x,
                      float y, float height, float radius, float inner_radius, float sky_light_factor) {
    auto rotation = engine::Matrix4x3rm<float>::identity();
    rotation.set_rotation_around_y(engine::radians(180.0f));
    builder->push_matrix();
    builder->multiply(rotation);
    auto flipped = *parameters;
    flipped.reversed = static_cast<std::uint8_t>(flipped.reversed ^ 1);
    build_bolt_flange(context, builder, target, style, segments, count, material, 1, &flipped, x, y, height, radius, inner_radius, sky_light_factor);
    builder->pop_matrix();
}

}
