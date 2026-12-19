#include "nolimits/support_footer_build.hpp"

#include "engine/file_path.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/matrix.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/main_application.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
namespace {

constexpr std::int32_t plain_model_options = 1;
constexpr std::int32_t tinted_model_options = 0x21;
constexpr std::int32_t plain_ring_options = 1;
constexpr std::int32_t tinted_ring_options = 0x31;
constexpr std::int32_t spawned_long_bolt_type = 0xc;
constexpr auto RING_MEDIUM_BEAM_LIMIT = 0.3;
constexpr double FULL_TURN_DOUBLE = engine::radians(360.0);
constexpr double THREE_QUARTER_TURN_DOUBLE = engine::radians(270.0);
constexpr double HALF_TURN_DOUBLE = engine::radians(180.0);
constexpr double QUARTER_TURN_DOUBLE = engine::radians(90.0);
constexpr std::uint32_t SPAWNED_BOLT_RENDER_LAYERS = 0x1000;

constexpr float QUARTER_TURN = engine::radians(90.0f);
constexpr float HALF_TURN = engine::radians(180.0f);
constexpr auto FOOTER_TOP_THICKNESS = 0.02f;
constexpr auto MOUNT_NUT_X = -0.045f;
constexpr auto MOUNT_NUT_Y = 0.01f;
constexpr auto MOUNT_NUT_Z = 0.1f;
constexpr auto MOUNT_NUT_SCALE = 0.032f;
constexpr auto MOUNT_BOLT_HEIGHT_OFFSET = 0.01f;
constexpr auto MOUNT_BOLT_SCALE = 0.024f;

constexpr auto WOOD_ROUND_MAIN = std::array{"base:data/coaster/footers/new203ds/wood-round-main-lod1",
                                            "base:data/coaster/footers/new203ds/wood-round-main-lod2",
                                            "base:data/coaster/footers/new203ds/wood-round-main-lod3"};
constexpr auto STEEL_ROUND_MAIN = std::array{"base:data/coaster/footers/new203ds/steel-round-main-lod1",
                                             "base:data/coaster/footers/new203ds/steel-round-main-lod2",
                                             "base:data/coaster/footers/new203ds/steel-round-main-lod3"};
constexpr auto WOOD_ROUND_BASE = std::array{"base:data/coaster/footers/new203ds/wood-round-base-lod1",
                                            "base:data/coaster/footers/new203ds/wood-round-base-lod2",
                                            "base:data/coaster/footers/new203ds/wood-round-base-lod3"};
constexpr auto STEEL_ROUND_BASE = std::array{"base:data/coaster/footers/new203ds/steel-round-base-lod1",
                                             "base:data/coaster/footers/new203ds/steel-round-base-lod2",
                                             "base:data/coaster/footers/new203ds/steel-round-base-lod3"};
constexpr auto STEEL_ROUND_TOP = std::array{"base:data/coaster/footers/new203ds/steel-round-top-lod1",
                                            "base:data/coaster/footers/new203ds/steel-round-top-lod2",
                                            "base:data/coaster/footers/new203ds/steel-round-top-lod3"};

std::shared_ptr<CreationMeshTemplate> load_footer_model(engine::JobState* context, char const* model_path, std::int32_t options,
                                                          float texture_scale = 0.7692308f) {
    auto* const cache = scene_object_cache_instance.get();
    engine::FilePath path(model_path);
    engine::Vector3<float> const scale = {.x = texture_scale, .y = texture_scale, .z = texture_scale};
    return cache->load_cached_model(context, &path, &options, &scale);
}

template <typename Path>
std::shared_ptr<CreationMeshTemplate> load_footer_model_by_level(engine::JobState* context, std::array<Path, 3> const& paths, std::int32_t level,
                                                                  std::int32_t options) {
    if (level == 1) {
        return load_footer_model(context, paths[1], options);
    }
    if (level != 0) {
        return load_footer_model(context, paths[2], options);
    }
    return load_footer_model(context, paths[0], options);
}

std::shared_ptr<CreationMeshTemplate> load_main_model(engine::JobState* context, FooterType type, std::int32_t level, std::int32_t options) {
    if (type == FooterType::steel_round) {
        return load_footer_model_by_level(context, STEEL_ROUND_MAIN, level, options);
    }
    if (type == FooterType::wood_square) {
        return load_footer_model(context, "base:data/coaster/footers/new203ds/wood-square-main-lod1", options);
    }
    if (type == FooterType::wood_round) {
        return load_footer_model_by_level(context, WOOD_ROUND_MAIN, level, options);
    }
    return load_footer_model(context, "base:data/coaster/footers/expnl16/footer-normal", options);
}

std::shared_ptr<CreationMeshTemplate> load_base_model(engine::JobState* context, FooterType type, std::int32_t level, std::int32_t options) {
    if (type == FooterType::steel_round) {
        return load_footer_model_by_level(context, STEEL_ROUND_BASE, level, options);
    }
    if (type == FooterType::wood_square) {
        return load_footer_model(context, "base:data/coaster/footers/new203ds/wood-square-base-lod1", options);
    }
    if (type == FooterType::wood_round) {
        return load_footer_model_by_level(context, WOOD_ROUND_BASE, level, options);
    }
    return load_footer_model(context, "base:data/coaster/footers/expnl16/footer-base-normal", options);
}

engine::Matrix4x3rm<float> diagonal_matrix(float x, float y, float z) {
    return {.rows = {{{x, 0.0f, 0.0f, 0.0f}, {0.0f, y, 0.0f, 0.0f}, {0.0f, 0.0f, z, 0.0f}}}};
}

struct RingPlan {
    std::int32_t count = 0;
    bool half_step = false;
    std::array<std::uint8_t, 16> bolt_enabled = {};
    std::array<std::uint8_t, 16> fin_enabled = {};
};

void enable_slots(std::array<std::uint8_t, 16>& slots, std::size_t first, std::size_t last) {
    for (auto index = first; index != last; ++index) {
        slots[index] = 1;
    }
}

RingPlan plan_ring(bool rectangular, double beam_size, FooterConnectionStyle connection_style) {
    RingPlan plan;
    if (rectangular) {
        if (beam_size > RING_MEDIUM_BEAM_LIMIT) {
            plan.count = 12;
            plan.half_step = true;
            enable_slots(plan.bolt_enabled, 0, 12);
            enable_slots(plan.fin_enabled, 0, 12);
            return plan;
        }
        plan.count = 8;
        enable_slots(plan.bolt_enabled, 0, 8);
        enable_slots(plan.fin_enabled, 0, 8);
        return plan;
    }
    plan.half_step = true;
    if (beam_size > 0.99) {
        plan.count = 12;
        if (connection_style == FooterConnectionStyle::extended_b) {
            plan.count = 16;
            enable_slots(plan.bolt_enabled, 1, 7);
            enable_slots(plan.bolt_enabled, 9, 15);
            enable_slots(plan.fin_enabled, 2, 7);
            enable_slots(plan.fin_enabled, 10, 15);
        }
        return plan;
    }
    if (beam_size > RING_MEDIUM_BEAM_LIMIT) {
        plan.count = 8;
        if (connection_style == FooterConnectionStyle::extended_b) {
            plan.count = 12;
            enable_slots(plan.bolt_enabled, 1, 5);
            enable_slots(plan.bolt_enabled, 7, 11);
            enable_slots(plan.fin_enabled, 2, 5);
            enable_slots(plan.fin_enabled, 8, 11);
        }
        return plan;
    }
    plan.count = 6;
    if (connection_style == FooterConnectionStyle::extended_b) {
        plan.count = 8;
        enable_slots(plan.bolt_enabled, 0, 8);
        enable_slots(plan.fin_enabled, 1, 4);
        enable_slots(plan.fin_enabled, 5, 8);
    }
    return plan;
}

std::size_t slot_of_ring_index(std::int32_t index, std::int32_t count) {
    auto const last = count - 1;
    return static_cast<std::size_t>(index < last ? index : last);
}
}

void weld_nearby_vertices(engine::MeshBase* mesh, float tolerance) {
    auto const count = mesh->get_vertex_count();
    auto const last = count - 2;
    if (last < 0) {
        return;
    }
    auto const squared_tolerance = tolerance * tolerance;
    for (std::int32_t first = 0;; ++first) {
        engine::Vector3<float> position;
        mesh->get_vertex_position(first, &position);
        for (std::int32_t other = first + 1; other < count; ++other) {
            engine::Vector3<float> candidate;
            mesh->get_vertex_position(other, &candidate);
            auto const delta_x = position.x - candidate.x;
            auto const delta_y = position.y - candidate.y;
            auto const delta_z = position.z - candidate.z;
            auto const y_squared = delta_y * delta_y;
            auto const planar_squared = delta_x * delta_x + y_squared;
            auto const squared_distance = delta_z * delta_z + planar_squared;
            if (squared_distance <= squared_tolerance) {
                mesh->set_vertex_position(other, &position);
            }
        }
        if (first == last) {
            return;
        }
    }
}

void append_support_footer_fin_nut(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget*, PathTable*,
                                   engine::Vector3<float> const* position, bool, bool, float scale) {
    auto const model = load_fourth_nut_model(context);
    auto const matrix = diagonal_matrix(scale, scale, scale);
    builder->push_matrix();
    builder->translate(position->x, position->y, position->z);
    builder->push_matrix();
    builder->multiply(matrix);
    if (model.get() != nullptr) {
        model->append_model(builder);
    }
    builder->pop_matrix();
    builder->pop_matrix();
}

void place_support_footer_bolt(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                               engine::Vector3<float> const* position, bool force_model, float scale) {
    auto const matrix = diagonal_matrix(scale, scale, scale);
    builder->push_matrix();
    builder->translate(position->x, position->y, position->z);
    builder->push_matrix();
    builder->multiply(matrix);
    if (force_model || !target->receives_objects()) {
        auto const model = load_first_bolt_model(context);
        if (model.get() != nullptr) {
            model->append_model(builder);
        }
    } else {
        auto const placed = builder->current_matrix();
        engine::Vector3<float> const origin = {.x = 0, .y = 0, .z = 0};
        std::uint32_t const render_layers = SPAWNED_BOLT_RENDER_LAYERS;
        target->place_bolt_or_nut(context, table, &placed, &origin, 1,
                          &render_layers, 1.0f, 1.0f);
    }
    builder->pop_matrix();
    builder->pop_matrix();
}

void place_support_footer_nut(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                              engine::Vector3<float> const* position, bool force_model, float scale) {
    auto const matrix = diagonal_matrix(scale, scale, scale);
    builder->push_matrix();
    builder->translate(position->x, position->y, position->z);
    builder->push_matrix();
    builder->multiply(matrix);
    if (force_model || !target->receives_objects()) {
        auto const model = load_first_nut_model(context);
        if (model.get() != nullptr) {
            model->append_model(builder);
        }
    } else {
        auto const placed = builder->current_matrix();
        engine::Vector3<float> const origin = {.x = 0, .y = 0, .z = 0};
        std::uint32_t const render_layers = SPAWNED_BOLT_RENDER_LAYERS;
        target->place_bolt_or_nut(context, table, &placed, &origin, 3,
                          &render_layers, 1.0f, 1.0f);
    }
    builder->pop_matrix();
    builder->pop_matrix();
}

void build_support_footer_mount(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                bool has_detailed_beam, bool cached, float mount_offset) {
    std::int32_t const options = plain_model_options;
    auto const model = load_footer_model(context, "base:data/coaster/footers/new20/wood-footer-mount", options, 1.2f);
    if (model.get() == nullptr) {
        return;
    }
    engine::Vector3<float> const first_nut = {.x = MOUNT_NUT_X, .y = MOUNT_NUT_Y, .z = MOUNT_NUT_Z};
    engine::Vector3<float> const second_nut = {.x = MOUNT_NUT_X, .y = MOUNT_NUT_Y, .z = -MOUNT_NUT_Z};
    builder->push_matrix();
    builder->rotate_around_y(QUARTER_TURN);
    builder->push_matrix();
    builder->translate(-mount_offset, 0.0f, 0.0f);
    model->append_model(builder);
    if (has_detailed_beam) {
        append_support_footer_fin_nut(context, builder, target, table, &first_nut, false, false, MOUNT_NUT_SCALE);
        append_support_footer_fin_nut(context, builder, target, table, &second_nut, false, false, MOUNT_NUT_SCALE);
    }
    builder->pop_matrix();
    if (has_detailed_beam) {
        builder->push_matrix();
        builder->rotate_around_z(QUARTER_TURN);
        auto const raised = mount_offset + MOUNT_BOLT_HEIGHT_OFFSET;
        engine::Vector3<float> const first_bolt = {.x = 0.12f, .y = raised, .z = 0.0f};
        place_support_footer_bolt(context, builder, target, table, &first_bolt, cached, MOUNT_BOLT_SCALE);
        engine::Vector3<float> const second_bolt = {.x = 0.04f, .y = raised, .z = 0.0f};
        place_support_footer_bolt(context, builder, target, table, &second_bolt, cached, MOUNT_BOLT_SCALE);
        builder->pop_matrix();
    }
    builder->push_matrix();
    builder->translate(mount_offset, 0.0f, 0.0f);
    builder->rotate_around_y(HALF_TURN);
    model->append_model(builder);
    if (has_detailed_beam) {
        append_support_footer_fin_nut(context, builder, target, table, &first_nut, false, false, MOUNT_NUT_SCALE);
        append_support_footer_fin_nut(context, builder, target, table, &second_nut, false, false, MOUNT_NUT_SCALE);
    }
    builder->pop_matrix();
    if (has_detailed_beam) {
        builder->push_matrix();
        builder->rotate_around_z(-QUARTER_TURN);
        auto const raised = mount_offset + MOUNT_BOLT_HEIGHT_OFFSET;
        engine::Vector3<float> const first_nut_position = {.x = -0.12f, .y = raised, .z = 0.0f};
        place_support_footer_nut(context, builder, target, table, &first_nut_position, cached, MOUNT_BOLT_SCALE);
        engine::Vector3<float> const second_nut_position = {.x = -0.04f, .y = raised, .z = 0.0f};
        place_support_footer_nut(context, builder, target, table, &second_nut_position, cached, MOUNT_BOLT_SCALE);
        builder->pop_matrix();
    }
    builder->pop_matrix();
}

void build_support_footer_top(engine::JobState* context, CreationMeshBuilder* builder, SupportFooterDescription const* description, bool* round_top,
                              float horizontal_scale, float vertical_scale) {
    *round_top = false;
    auto const options = description->color.tinted ? tinted_model_options : plain_model_options;
    std::shared_ptr<CreationMeshTemplate> model;
    if (description->type == FooterType::steel_box) {
        model = load_footer_model(context, "base:data/coaster/footers/expnl16/top-box-normal", options);
    } else if (description->type == FooterType::steel_round) {
        *round_top = true;
        model = load_footer_model_by_level(context, STEEL_ROUND_TOP, description->level_of_detail, options);
    } else {
        return;
    }
    if (model.get() == nullptr) {
        return;
    }
    builder->push_matrix();
    auto const doubled = horizontal_scale + horizontal_scale;
    builder->multiply(diagonal_matrix(doubled, vertical_scale, doubled));
    model->append_model(builder);
    builder->pop_matrix();
}

void build_support_footer_model(engine::JobState* context, GameObjectRegistrationTarget* target, PathTable* table,
                                SupportFooterDescription const* description, engine::Vector3<float> const* position, CreationMeshBuilder* builder,
                                float rotation, float value) {
    auto connection_style = description->connection_style;
    auto const options = description->color.tinted ? tinted_model_options : plain_model_options;
    auto const main_model = load_main_model(context, description->type, description->level_of_detail, options);
    auto const* const model = main_model.get();
    if (model == nullptr) {
        return;
    }
    auto const model_center = model->bounds.center.y;
    auto const model_half_height = model->bounds.half_extents.y;
    auto const width = description->width;
    auto const previous_normalizing = builder->normalizes_vectors;
    builder->normalizes_vectors = true;
    engine::Matrix4x3rm<float> placement = engine::Matrix4x3rm<float>::identity();
    if (description->applies_instancing_flags) {
        placement.rows = {{{1.0f, 0.0f, 0.0f, position->x}, {0.0f, 1.0f, 0.0f, position->y}, {0.0f, 0.0f, 1.0f, position->z}}};
        placement.rotate_locally_around_y(-rotation);
    }
    builder->push_matrix();
    builder->multiply(placement);
    if (description->has_mount) {
        build_support_footer_mount(context, builder, target, table, description->has_detailed_beam, description->cached,
                                   description->mount_offset);
    }
    auto const shrunk = description->type == FooterType::steel_box && description->connection_style == FooterConnectionStyle::extended_b;
    auto const shrunk_depth = width * 0.7f;
    auto const depth = shrunk ? shrunk_depth : width;
    builder->push_matrix();
    builder->multiply(diagonal_matrix(width, width, depth));
    bool round_top = false;
    build_support_footer_top(context, builder, description, &round_top, 0.5f, FOOTER_TOP_THICKNESS / width);
    model->append_model(builder);
    auto const model_bottom = model_center - model_half_height;
    auto const scaled_bottom = model_bottom * width;
    auto remaining = scaled_bottom + description->height;
    if (remaining > 0.0f) {
        auto const base_model = load_base_model(context, description->type, description->level_of_detail, options);
        if (description->type == FooterType::wood_square || description->type == FooterType::wood_round) {
            connection_style = FooterConnectionStyle::simple;
        }
        auto const* const base = base_model.get();
        if (base != nullptr) {
            auto const base_center = base->bounds.center.y;
            auto const base_half_height = base->bounds.half_extents.y;
            auto const base_top = base_center + base_half_height;
            auto const base_lower = base_center - base_half_height;
            auto const scaled_top = base_top * width;
            auto const scaled_lower = base_lower * width;
            auto const piece_length = scaled_top - scaled_lower;
            if (piece_length > 0x1p-22f) {
                builder->push_matrix();
                builder->translate(0.0f, model_bottom - base_top, 0.0f);
                auto const step = -(base_top - base_lower);
                do {
                    base->append_model(builder);
                    builder->translate(0.0f, step, 0.0f);
                    remaining = remaining - piece_length;
                } while (remaining > 0.0f);
                builder->pop_matrix();
            }
        }
    }
    weld_nearby_vertices(builder->mesh.get(), 0.001f);
    builder->pop_matrix();
    if (description->has_detailed_beam && description->has_bolt_ring) {
        build_support_footer_bolt_ring(context, builder, target, table, connection_style, false, description, width * 0.5f, FOOTER_TOP_THICKNESS, rotation, value);
    }
    builder->pop_matrix();
    builder->normalizes_vectors = previous_normalizing;
}

void build_support_footer_bolt_ring(engine::JobState* context, CreationMeshBuilder* builder, GameObjectRegistrationTarget* target, PathTable* table,
                                    FooterConnectionStyle connection_style, bool, SupportFooterDescription const* description, float half_width, float bolt_height,
                                    float rotation, float sky_light_factor) {
    auto const options = description->color.tinted ? tinted_ring_options : plain_ring_options;
    engine::Matrix4x3rm<float> yaw;
    yaw.set_rotation_around_y(rotation);
    engine::Vector3<float> rotated;
    engine::transform_point_matrix4x3rm_dispatched(yaw, description->beam_direction, rotated);
    float tilt_x = 0.0f;
    float tilt_z = 0.0f;
    if (std::fabs(rotated.y) >= 0x1p-22f) {
        tilt_x = rotated.x / rotated.y;
        tilt_z = rotated.z / rotated.y;
        if (rotated.y < 0.0f) {
            tilt_x = -tilt_x;
            tilt_z = -tilt_z;
        }
    }
    auto const tilt_z_squared = tilt_z * tilt_z;
    auto const tilt = std::sqrt(tilt_x * tilt_x + tilt_z_squared);
    std::shared_ptr<CreationMeshTemplate> fin_model;
    auto has_fin_model = false;
    auto fin_factor = 0.0f;
    if (connection_style != FooterConnectionStyle::simple) {
        auto const tilt_double = static_cast<double>(tilt);
        if (connection_style == FooterConnectionStyle::extended_b) {
            if (tilt_double < 0.4) {
                fin_model = load_footer_model(context, "base:data/coaster/footers/expnl16/tri_fin_arrow", options);
                has_fin_model = true;
                fin_factor = 0.91f;
            }
        } else if (tilt_double < 0.05) {
            fin_model = load_footer_model(context, "base:data/coaster/footers/expnl16/tri_fin", options);
            has_fin_model = true;
            fin_factor = 0.65f;
        }
    }
    auto const beam_size = description->beam_size;
    auto const power = std::pow(beam_size, 0.7f);
    auto const cached = description->cached;
    if (!has_fin_model && !description->has_detailed_beam) {
        return;
    }
    auto const fin_width = fin_factor * beam_size;
    auto const bolt_scale = power * 0.1f;
    auto const plate = bolt_scale * 1.8f;
    auto const rectangular = description->beam_rectangular;
    auto const plan = plan_ring(rectangular, static_cast<double>(beam_size), connection_style);
    auto const fin_depth = beam_size * 0.25f;
    auto const plate_double = static_cast<double>(plate);
    auto const inner_double = plate_double * -0.55 + static_cast<double>(half_width);
    auto const inner_radius = static_cast<float>(inner_double);
    auto const tilt_factor = static_cast<double>(tilt) * 0.3 + 0.5;
    auto const lift = plate_double * 0.5 * 1.2;
    auto const outer_double = tilt_factor * static_cast<double>(beam_size) + lift;
    auto const outer_radius = static_cast<float>(outer_double);
    auto const smaller_radius = outer_radius < inner_radius ? outer_radius : inner_radius;
    auto const radius = outer_radius > 0.0f ? smaller_radius : 0.0f;
    auto const negative_radius = -radius;
    auto const radius_double = static_cast<double>(radius);
    auto const count_double = static_cast<double>(plan.count);
    for (std::int32_t index = 0; index != plan.count; ++index) {
        auto const base = static_cast<double>(index);
        auto const shifted = base + 0.5;
        if (description->has_detailed_beam) {
            auto const fraction = (plan.half_step ? shifted : base) / count_double;
            float x = 0.0f;
            float z = 0.0f;
            if (rectangular) {
                if (fraction >= 0.125 && fraction < 0.875) {
                    auto const first = static_cast<float>(((fraction - 0.75) * -8.0) * radius_double);
                    auto const second = static_cast<float>(((fraction - 0.5) * -8.0) * radius_double);
                    auto const third = static_cast<float>(((fraction - 0.25) * 8.0) * radius_double);
                    auto const edge_x = fraction >= 0.625 ? negative_radius : second;
                    auto const edge_z = fraction >= 0.625 ? first : radius;
                    x = fraction >= 0.375 ? edge_x : radius;
                    z = fraction >= 0.375 ? edge_z : third;
                } else {
                    auto const wrapped = fraction > 0.5 ? fraction - 1.0 : fraction;
                    x = static_cast<float>((wrapped * 8.0) * radius_double);
                    z = negative_radius;
                }
            } else {
                auto const sine = std::sin(fraction * FULL_TURN_DOUBLE);
                auto const cosine = std::cos(fraction * FULL_TURN_DOUBLE);
                x = static_cast<float>(sine * radius_double);
                z = static_cast<float>(cosine * -radius_double);
                if (connection_style == FooterConnectionStyle::extended_b && plan.bolt_enabled[slot_of_ring_index(index, plan.count)] == 0) {
                    continue;
                }
            }
            builder->push_matrix();
            builder->translate(x, bolt_height, z);
            builder->scale(bolt_scale);
            auto const random = engine::random_fraction();
            builder->rotate_around_y(static_cast<float>(random * 0x1.921fb6p2 + (1.0 - random) * 0.0));
            if (cached || !target->receives_objects()) {
                build_bolt_geometry_type_twelve(context, builder);
            } else {
                auto const placed = builder->current_matrix();
                std::uint32_t const render_layers = SPAWNED_BOLT_RENDER_LAYERS;
                target->spawn_bolt_or_nut(context, table, &placed,
                                  spawned_long_bolt_type, &render_layers, sky_light_factor);
            }
            builder->pop_matrix();
        }
        if (!has_fin_model || fin_model.get() == nullptr) {
            continue;
        }
        auto const fin_fraction = (plan.half_step ? base : shifted) / count_double;
        auto const half_beam = description->beam_size * 0.5f;
        float fin_x = 0.0f;
        float fin_z = 0.0f;
        double fin_yaw = 0.0;
        if (rectangular) {
            if (fin_fraction >= 0.125 && fin_fraction < 0.875) {
                auto const first = static_cast<float>(((fin_fraction - 0.75) * -8.0) * radius_double);
                auto const second = static_cast<float>(((fin_fraction - 0.5) * -8.0) * radius_double);
                auto const upper_yaw = fin_fraction >= 0.625 ? THREE_QUARTER_TURN_DOUBLE : HALF_TURN_DOUBLE;
                auto const edge_x = fin_fraction >= 0.625 ? -half_beam : second;
                auto const edge_z = fin_fraction >= 0.625 ? first : half_beam;
                auto const along = static_cast<float>(((fin_fraction - 0.25) * 8.0) * radius_double);
                fin_yaw = fin_fraction >= 0.375 ? upper_yaw : QUARTER_TURN_DOUBLE;
                fin_x = fin_fraction >= 0.375 ? edge_x : half_beam;
                fin_z = fin_fraction >= 0.375 ? edge_z : along;
            } else {
                auto const wrapped = fin_fraction > 0.5 ? fin_fraction - 1.0 : fin_fraction;
                fin_x = static_cast<float>((wrapped * 8.0) * radius_double);
                fin_z = -half_beam;
            }
        } else {
            if (connection_style == FooterConnectionStyle::extended_b && plan.fin_enabled[slot_of_ring_index(index, plan.count)] == 0) {
                continue;
            }
            fin_yaw = fin_fraction * FULL_TURN_DOUBLE;
            auto const sine = std::sin(fin_yaw);
            auto const cosine = std::cos(fin_yaw);
            fin_x = static_cast<float>(sine * static_cast<double>(half_beam));
            fin_z = static_cast<float>(cosine * static_cast<double>(-half_beam));
        }
        engine::Matrix4x3rm<float> fin_placement = {
            .rows = {{{1.0f, 0.0f, 0.0f, fin_x}, {0.0f, 1.0f, 0.0f, bolt_height}, {0.0f, 0.0f, 1.0f, fin_z}}}};
        engine::Matrix4x3rm<float> const lean = {.rows = {{{1.0f, tilt_x, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, tilt_z, 1.0f, 0.0f}}}};
        fin_placement.premultiply(lean);
        fin_placement.rotate_locally_around_y(-static_cast<float>(fin_yaw));
        for (auto& row : fin_placement.rows) {
            row[0] = 0.012f * row[0];
            row[1] = fin_width * row[1];
            row[2] = fin_depth * row[2];
        }
        builder->push_matrix();
        builder->multiply(fin_placement);
        fin_model->append_model(builder);
        builder->pop_matrix();
    }
}
}

