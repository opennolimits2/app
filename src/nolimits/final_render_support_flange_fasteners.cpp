#include "nolimits/final_render_support_flange.hpp"

#include "nolimits/bolt_flange_parameters.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render.hpp"
#include "engine/scalar_math.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::array<double, 24> CIRCLE_LOOKUP_THRESHOLDS = {
    0.055, 0.065, 0.076, 0.086, 0.097, 0.107,
    0.118, 0.144, 0.17, 0.197, 0.222, 0.274,
    0.326, 0.378, 0.428, 0.48, 0.532, 0.634,
    0.738, 0.842, 0.946, 1.048, 1.152, 1.256,
};

constexpr std::array<double, 24> CIRCLE_DIAMETERS = {
    0.15, 0.165, 0.175, 0.185, 0.2, 0.21,
    0.22, 0.25, 0.285, 0.315, 0.34, 0.395,
    0.445, 0.505, 0.565, 0.615, 0.67, 0.78,
    0.895, 1.015, 1.115, 1.23, 1.34, 1.455,
};

constexpr std::array<std::int32_t, 24> CIRCLE_FASTENER_COUNTS = {4, 4, 4, 4, 4, 8, 8, 8, 8, 8, 12, 12, 12, 16, 16, 20, 20, 20, 24, 24, 28, 28, 32, 32};

constexpr std::int32_t CIRCLE_EXTENSION_COUNT = 32;
constexpr auto RING_DIAMETER_OVERRIDE = 0.1f;
constexpr std::int32_t MINIMUM_RING_COUNT = 4;
constexpr std::int32_t MAXIMUM_ROW_COUNT = 16;

void place_plate_fastener(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                          engine::Vector3<float> const& position, std::int32_t is_nut, std::int32_t type, std::uint32_t render_layers, float spread,
                          float sky_light_factor) {
    if (!target->receives_objects()) {
        add_random_bolt_mesh(builder, &position, is_nut, 0, spread);
        return;
    }
    auto const matrix = builder->current_matrix();
    auto const* const scale_source = matrix.is_identity() ? nullptr : &matrix;
    auto const rotation = random_bolt_matrix(scale_source, &position, spread);
    auto const combined = matrix * rotation;
    target->spawn_bolt_or_nut(context, style, &combined, type, &render_layers, sky_light_factor);
}

void place_column_pair(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                       engine::Vector3<float> const& upper, float lower_y, std::int32_t is_nut, std::int32_t type, std::uint32_t render_layers,
                       float spread, float sky_light_factor) {
    place_plate_fastener(context, builder, target, style, upper, is_nut, type, render_layers, spread, sky_light_factor);
    place_plate_fastener(context, builder, target, style, {.x = -upper.x, .y = lower_y, .z = upper.z}, is_nut, type, render_layers, spread,
                         sky_light_factor);
}

void place_row_pair(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                    engine::Vector3<float> const& right, float left_x, std::int32_t is_nut, std::int32_t type, std::uint32_t render_layers,
                    float spread, float sky_light_factor) {
    place_plate_fastener(context, builder, target, style, right, is_nut, type, render_layers, spread, sky_light_factor);
    place_plate_fastener(context, builder, target, style, {.x = left_x, .y = -right.y, .z = right.z}, is_nut, type, render_layers, spread,
                         sky_light_factor);
}

std::int32_t clamp_fastener_count(std::int32_t raw) {
    auto const limited = raw < MAXIMUM_ROW_COUNT ? raw : MAXIMUM_ROW_COUNT;
    return limited > 1 ? limited : 1;
}
}

SupportBoltCircle support_bolt_circle(float radius) {
    auto const scaled = static_cast<double>(radius) * 1.999;
    for (std::size_t index = 0; index != CIRCLE_LOOKUP_THRESHOLDS.size(); ++index) {
        if (scaled <= CIRCLE_LOOKUP_THRESHOLDS[index]) {
            auto const half_diameter = CIRCLE_DIAMETERS[index] * 0.5;
            return {.radius = static_cast<float>(half_diameter), .count = CIRCLE_FASTENER_COUNTS[index]};
        }
    }
    return {.radius = radius + 0.2f, .count = CIRCLE_EXTENSION_COUNT};
}

void build_support_plate_fasteners(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                   PathTable* style, std::int32_t places_fasteners, engine::RefObject* material, std::int32_t is_nut,
                                   std::int32_t upper_layer, float width, float height, float sky_light_factor) {
    std::uint32_t const render_layers = upper_layer != 0 ? 0x1000u : 0x10000u;
    builder->set_default_material(material);
    auto const larger = width < height ? height : width;
    double standard_diameter;
    double wall_thickness;
    standard_tube_dimensions(larger, standard_diameter, wall_thickness);
    auto const larger_double = static_cast<double>(larger);
    auto const half_larger = larger_double * 0.5;
    auto const circle = support_bolt_circle(static_cast<float>(half_larger));
    auto const gap = static_cast<double>(circle.radius) - larger_double * 0.5;
    auto const perimeter = static_cast<float>(gap * 0.6 + half_larger) * engine::radians(360.0f);
    auto const ring_count = circle.count > MINIMUM_RING_COUNT ? circle.count : MINIMUM_RING_COUNT;
    auto const step = perimeter / static_cast<float>(ring_count);
    auto const inset = static_cast<float>(gap * 0.5);
    auto const padded_width = inset * 2.0f + width;
    auto const padded_height = inset * 2.0f + height;
    auto const column_count = clamp_fastener_count(static_cast<std::int32_t>(padded_width / step));
    auto const row_count = clamp_fastener_count(static_cast<std::int32_t>(padded_height / step));
    auto const overhang = circle.radius * 2.0f - larger;
    auto const extended_height = overhang + height;
    auto const extended_width = overhang + width;
    auto const half_overhang = overhang * 0.5f;
    auto const left = extended_width * -0.5f;
    auto const half_overhang_double = static_cast<double>(half_overhang);
    auto const upper = static_cast<float>(static_cast<double>(extended_height) * 0.5 - half_overhang_double);
    auto const wall = static_cast<float>(wall_thickness);
    auto const inner_left = static_cast<float>(static_cast<double>(-extended_width) * 0.5 + half_overhang_double);
    auto const spread_double = gap * 0.3f;
    auto const inner_right = static_cast<float>(static_cast<double>(extended_width) * 0.5 - half_overhang_double);
    auto const lower = static_cast<float>(static_cast<double>(-extended_height) * 0.5 + half_overhang_double);
    auto const top = extended_height * 0.5f;
    auto const right = extended_width * 0.5f;
    auto const bottom = extended_height * -0.5f;
    auto const depth = static_cast<float>(standard_diameter);
    auto const corners = std::array<engine::Vector3<float>, 16>{{
        {.x = left, .y = upper, .z = wall},
        {.x = inner_left, .y = top, .z = wall},
        {.x = inner_right, .y = top, .z = wall},
        {.x = right, .y = upper, .z = wall},
        {.x = right, .y = lower, .z = wall},
        {.x = inner_right, .y = bottom, .z = wall},
        {.x = inner_left, .y = bottom, .z = wall},
        {.x = left, .y = lower, .z = wall},
        {.x = left, .y = upper, .z = depth},
        {.x = inner_left, .y = top, .z = depth},
        {.x = inner_right, .y = top, .z = depth},
        {.x = right, .y = upper, .z = depth},
        {.x = right, .y = lower, .z = depth},
        {.x = inner_right, .y = bottom, .z = depth},
        {.x = inner_left, .y = bottom, .z = depth},
        {.x = left, .y = lower, .z = depth},
    }};
    builder->add_flat_quad(corners[0], corners[8], corners[9], corners[1], nullptr);
    builder->add_flat_quad(corners[1], corners[9], corners[10], corners[2], nullptr);
    builder->add_flat_quad(corners[2], corners[10], corners[11], corners[3], nullptr);
    builder->add_flat_quad(corners[3], corners[11], corners[12], corners[4], nullptr);
    builder->add_flat_quad(corners[4], corners[12], corners[13], corners[5], nullptr);
    builder->add_flat_quad(corners[5], corners[13], corners[14], corners[6], nullptr);
    builder->add_flat_quad(corners[6], corners[14], corners[15], corners[7], nullptr);
    builder->add_flat_quad(corners[7], corners[15], corners[8], corners[0], nullptr);
    builder->normal = {.x = 0.0f, .y = 0.0f, .z = -1.0f};
    auto const first_vertex = builder->vertex_count();
    for (std::size_t index = 0; index != 8; ++index) {
        builder->add_vertex(corners[index]);
    }
    builder->add_triangle_fan(first_vertex, 8, true);
    auto const inset_double = static_cast<double>(inset);
    auto const bolt_y = static_cast<float>(static_cast<double>(height) * 0.5 + inset_double);
    builder->normal = {.x = 0.0f, .y = 0.0f, .z = 1.0f};
    auto const second_first_vertex = builder->vertex_count();
    for (std::size_t index = 8; index != 16; ++index) {
        builder->add_vertex(corners[index]);
    }
    auto const bolt_x = static_cast<float>(static_cast<double>(width) * 0.5 + inset_double);
    auto const spread = static_cast<float>(spread_double);
    builder->add_triangle_fan(second_first_vertex, 8, false);
    builder->set_default_material(nullptr);
    auto const negative_bolt_x = -bolt_x;
    auto const negative_bolt_y = -bolt_y;
    auto const type = is_nut != 0 ? 3 : 1;
    if (places_fasteners == 0) {
        return;
    }
    auto const column_step = padded_width / static_cast<float>(column_count);
    for (std::int32_t index = 0; index != column_count; ++index) {
        auto const x = (static_cast<float>(index) + 0.5f) * column_step + negative_bolt_x;
        place_column_pair(context, builder, target, style, {.x = x, .y = bolt_y, .z = depth}, negative_bolt_y, is_nut, type, render_layers, spread,
                          sky_light_factor);
    }
    auto const row_step = padded_height / static_cast<float>(row_count);
    for (std::int32_t index = 0; index != row_count; ++index) {
        auto const y = (static_cast<float>(index) + 0.5f) * row_step + negative_bolt_y;
        place_row_pair(context, builder, target, style, {.x = bolt_x, .y = y, .z = depth}, negative_bolt_x, is_nut, type, render_layers, spread,
                       sky_light_factor);
    }
}

void build_support_plate_bolts(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                               std::int32_t places_fasteners, engine::RefObject* material, std::int32_t upper_layer, float width, float height,
                               float sky_light_factor) {
    build_support_plate_fasteners(context, builder, target, style, places_fasteners, material, 0, upper_layer, width, height, sky_light_factor);
}

void build_support_plate_nuts(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* style,
                              std::int32_t places_fasteners, engine::RefObject* material, std::int32_t upper_layer, float width, float height,
                              float sky_light_factor) {
    engine::Matrix4x3rm<float> rotation;
    rotation.set_rotation_around_y(engine::radians(180.0f));
    builder->push_matrix();
    builder->multiply(rotation);
    build_support_plate_fasteners(context, builder, target, style, places_fasteners, material, 1, upper_layer, width, height, sky_light_factor);
    builder->pop_matrix();
}

void build_support_flange_bolt_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                    PathTable* style, std::int32_t segments, std::int32_t places_bolts, engine::RefObject* material,
                                    std::int32_t upper_layer, float x, float y, float height, float radius, float sky_light_factor) {
    auto const circle = support_bolt_circle(radius);
    BoltFlangeParameters const parameters = {.start_angle = 0.0f,
                                             .bolt_size = 0.0f,
                                             .diameter_override = RING_DIAMETER_OVERRIDE,
                                             .reversed = false,
                                             .adds_wedge_heads = false,
                                             .places_bolts = places_bolts != 0,
                                             .skips_plate = false,
                                             .sinks_into_tube = false,
                                             .low_render_layer = upper_layer != 0,
                                             .overrides_diameter = false};
    build_bolt_flange(context, builder, target, style, segments, places_bolts != 0 ? circle.count : 0, material, 0, &parameters, x, y, height,
                      circle.radius, radius, sky_light_factor);
}

void build_support_flange_nut_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target,
                                   PathTable* style, std::int32_t segments, std::int32_t places_bolts, engine::RefObject* material,
                                   std::int32_t upper_layer, float x, float y, float height, float radius, float sky_light_factor) {
    auto const circle = support_bolt_circle(radius);
    auto const count = places_bolts != 0 ? circle.count : 0;
    engine::Matrix4x3rm<float> rotation;
    rotation.set_rotation_around_y(engine::radians(180.0f));
    builder->push_matrix();
    builder->multiply(rotation);
    BoltFlangeParameters const parameters = {.start_angle = 0.0f,
                                             .bolt_size = 0.0f,
                                             .diameter_override = RING_DIAMETER_OVERRIDE,
                                             .reversed = true,
                                             .adds_wedge_heads = false,
                                             .places_bolts = places_bolts != 0,
                                             .skips_plate = false,
                                             .sinks_into_tube = false,
                                             .low_render_layer = upper_layer != 0,
                                             .overrides_diameter = false};
    build_bolt_flange(context, builder, target, style, segments, count, material, 1, &parameters, x, y, height, circle.radius, radius,
                      sky_light_factor);
    builder->pop_matrix();
}
}
