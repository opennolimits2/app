#include "nolimits/final_render_station_building.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/track_distance.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_segmentation.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {

namespace {

constexpr std::int32_t model_options = 1;
constexpr auto MODEL_SCALE = 0.7692308f;
constexpr auto HALF = 0.5f;
constexpr auto RAIL_HEIGHT = 0.8f;
constexpr auto LOWER_RAIL_HEIGHT = 0.2f;
constexpr auto NEGATIVE_SIDE_OFFSET = -2.0f;
constexpr auto BEAM_SIZE = 0.0381f;

void add_beam(CreationMeshBuilder* builder, engine::RefObject* material, engine::Vector3<float> const& from, engine::Vector3<float> const& to) {
    auto const options = BoxBeamOption{};
    engine::Vector3<float> const up = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
    builder->add_box_beam(material, options, from, to, BEAM_SIZE, BEAM_SIZE, 0.0f, false, up, false, up);
}

void add_rail_pair(CreationMeshBuilder* builder, engine::RefObject* material, float x, float start, float end) {
    add_beam(builder, material, {.x = x, .y = RAIL_HEIGHT, .z = start}, {.x = x, .y = RAIL_HEIGHT, .z = end});
    add_beam(builder, material, {.x = x, .y = LOWER_RAIL_HEIGHT, .z = start}, {.x = x, .y = LOWER_RAIL_HEIGHT, .z = end});
}

void add_posts(CreationMeshBuilder* builder, engine::RefObject* material, float x, float width, float end) {
    auto const count = segment_count(SegmentRounding::nearest, static_cast<double>(width), 0.15f);
    if (count < 2) {
        return;
    }
    auto const end_double = static_cast<double>(end);
    auto const width_double = static_cast<double>(width);
    for (std::int32_t index = 1; index != count; ++index) {
        auto const position = segment_boundary_position(index, count, width_double, width_double, 0.0, width_double);
        auto const z = static_cast<float>(position - end_double);
        engine::Vector3<float> const lower = {.x = x, .y = LOWER_RAIL_HEIGHT, .z = z};
        engine::Vector3<float> const upper = {.x = x, .y = RAIL_HEIGHT, .z = z};
        std::uint32_t options = 0;
        engine::Vector3<float> const zero = {.x = 0.0f, .y = 0.0f, .z = 0.0f};
        builder->add_tube(material, 4, options, lower, upper, 0.01778f, false, zero, false, zero);
    }
}

}

void build_row_separator_mesh(engine::JobState* job_state, PathTable* table, CreationMeshBuilder* builder, std::uint32_t color,
                              engine::Matrix4x3rm<float> const* frame, bool low_detail) {
    engine::FilePath path;
    if (low_detail) {
        engine::FilePath decoded("base:data/stations/standard/rowseparator_lod1.lwo");
        path.assign_moved(decoded);
    } else {
        engine::FilePath decoded("base:data/stations/standard/rowseparator.lwo");
        path.assign_moved(decoded);
    }
    std::int32_t const options = model_options;
    engine::Vector3<float> const scale = {.x = MODEL_SCALE, .y = MODEL_SCALE, .z = MODEL_SCALE};
    auto const model = scene_object_cache_instance->load_cached_model(job_state, &path, &options, &scale);
    if (model.get() == nullptr) {
        return;
    }
    auto found = model->find_material("INTERNAL0");
    if (found.get() == nullptr) {
        return;
    }
    std::uint16_t const material_options = 0;
    auto replacement = cached_autometal_color_material(table, job_state, color, &material_options);
    model->replace_material(found.get(), replacement.get());
    builder->push_matrix();
    builder->multiply(*frame);
    model.get()->append_model_to_builder(builder,
                                         {.scale = {.x = 1.0f, .y = 1.0f, .z = 1.0f},
                                          .offset_position = {.x = frame->rows[0][3], .y = frame->rows[1][3], .z = frame->rows[2][3]},
                                          .randomizes_offset = true},
                                         nullptr);
    builder->pop_matrix();
    model->replace_material(static_cast<engine::Material*>(replacement.get()), found.get());
}

void build_row_separator_end_mesh(engine::JobState* job_state, CreationMeshBuilder* builder, PathTable* table, std::uint32_t color,
                                  engine::Matrix4x3rm<float> const* frame, bool low_detail, float width) {
    if (width < 0.2f) {
        build_row_separator_mesh(job_state, table, builder, color, frame, low_detail);
        builder->mesh->remove_unreferenced_vertices();
        return;
    }
    auto const near_z = width * -HALF;
    engine::Matrix4x3rm<float> const near_shift = {{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, near_z}}}};
    auto const first_frame = *frame * near_shift;
    build_row_separator_mesh(job_state, table, builder, color, &first_frame, low_detail);
    auto const far_z = width * HALF;
    engine::Matrix4x3rm<float> const far_shift = {{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, far_z}}}};
    auto const second_frame = *frame * far_shift;
    build_row_separator_mesh(job_state, table, builder, color, &second_frame, low_detail);
    std::uint16_t const material_options = 0;
    auto material = cached_autometal_color_material(table, job_state, color, &material_options);
    builder->push_matrix();
    builder->multiply(*frame);
    add_rail_pair(builder, material.get(), 0.0f, near_z, far_z);
    add_posts(builder, material.get(), 0.0f, width, far_z);
    add_rail_pair(builder, material.get(), NEGATIVE_SIDE_OFFSET, near_z, far_z);
    add_posts(builder, material.get(), NEGATIVE_SIDE_OFFSET, width, far_z);
    builder->pop_matrix();
    builder->mesh->remove_unreferenced_vertices();
}

}
