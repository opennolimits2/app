#include "nolimits/final_rail_road_bed_spine.hpp"
#include "nolimits/final_render_element.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/final_render_profiles.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/scoped_creation_mesh_builder.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_mesh.hpp"

#include <cstdint>
#include <new>

namespace nolimits {

namespace {

constexpr double SHOULDER_SCALE_FACTOR = 0.4f;
constexpr auto MAPPING_FACTOR = 0.45454547f;
constexpr auto TEXTURE_DIVISOR = 2.2;

}

void RailProfile::build_rail_road_bed(double bed_width, double scale, double base_height) {
    auto const edge_x = static_cast<float>(bed_width * 0x1.e66666p-1);
    auto const edge_y = static_cast<float>(scale * -0.5 + base_height);
    add_point({.x = -edge_x, .y = edge_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const inner_x = static_cast<float>(bed_width * 0x1.0a3d7p-1);
    auto const inner_y = static_cast<float>(scale * -0x1.47ae14p-3 + base_height);
    add_point({.x = -inner_x, .y = inner_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const half_width = bed_width * 0.5;
    auto const half_scale = scale * 0.5;
    auto const shoulder_x = static_cast<float>(half_width * 0x1.333334p-1 + half_scale * SHOULDER_SCALE_FACTOR);
    auto const shoulder_y = static_cast<float>(scale * -0x1.eb851ep-6 + base_height);
    add_point({.x = -shoulder_x, .y = shoulder_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const slope_x = static_cast<float>(half_width * 0x1.999998p-3 + half_scale * 0x1.99999ap-1);
    auto const slope_y = static_cast<float>(base_height + 0.0);
    add_point({.x = -slope_x, .y = slope_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const flank_x = static_cast<float>(scale * SHOULDER_SCALE_FACTOR);
    add_point({.x = -flank_x, .y = slope_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    auto const top_x = static_cast<float>(scale * 0x1.99999ap-3);
    auto const top_y = static_cast<float>(scale * -0x1.47ae14p-6 + base_height);
    add_point({.x = -top_x, .y = top_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = top_x, .y = top_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = flank_x, .y = slope_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = slope_x, .y = slope_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = shoulder_x, .y = shoulder_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = inner_x, .y = inner_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_point({.x = edge_x, .y = edge_y}, {.x = 0.0f, .y = 0.0f}, 0.0f);
    add_triangle(5, 0, 6);
    add_triangle(6, 0, 0xb);
    add_triangle(3, 2, 4);
    add_triangle(4, 2, 5);
    add_triangle(7, 6, 8);
    add_triangle(8, 6, 9);
    add_triangle(2, 1, 5);
    add_triangle(5, 1, 0);
    add_triangle(0xa, 9, 6);
    add_triangle(0xa, 6, 0xb);
    auto const mapped_x = (edge_x + edge_x) * MAPPING_FACTOR;
    auto const mapped_y = (slope_y - edge_y) * MAPPING_FACTOR;
    map_positions({.x = 0.0f, .y = 0.0f}, {.x = mapped_x, .y = mapped_y});
    assign_texture_coordinates(static_cast<float>(closed_length() / TEXTURE_DIVISOR), 0);
    prepare_edges(false, false);
}

void FinalRailRoadBedSpine::build(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const*, std::int32_t level,
                                    bool local_space, TubeFlag const* flags, double length, double start_position, double end_position, double,
                                    double bed_width, double scale, double base_height, double first_offset, std::int32_t count,
                                    std::int32_t ring_count, double second_offset) {
    auto const track_length = track->trace_length(TrackTrace::center);
    auto const build_flags = *flags;
    auto material = [&] {
        auto path = nolimits2_resource_path();
        path.append_component("scenicrailroad/track/ballast.nl2mat");
        return find_material(second_source, first_source, path);
    }();
    RailProfile profile;
    profile.build_rail_road_bed(bed_width, scale, base_height);
    ScopedCreationMeshBuilder scoped_builder;
    auto* const builder = scoped_builder.builder;
    profile.sweep(builder, material.get(), count, ring_count, track, local_space, has_flag(build_flags, TubeFlag::start_cap),
                  has_flag(build_flags, TubeFlag::end_cap), false, nullptr, track_length, length, start_position, end_position, first_offset, second_offset,
                  TEXTURE_DIVISOR);
    if (engine::EngineInitParameters::instance().vertex_cache_size >= 1) {
        builder->mesh->reorder_vertices_by_first_use();
    }
    {
        auto* const model = new engine::Model();
        engine::IntrusivePointer<engine::Model> model_holder{model};
        model->add_mesh(builder->mesh.get());
        if (material.get() != nullptr) {
            model->add_material(material.get(), true);
        }
        engine::ShaderFlag attach_flags{};
        attach_model(static_cast<engine::JobState*>(first_source), static_cast<PathTable*>(second_source), model, &attach_flags, level, !local_space);
    }
    if (builder->mesh == nullptr) {
        return;
    }
    if (!has_flag(build_flags, TubeFlag::secondary_mesh)) {
        return;
    }
    auto const secondary_mesh = builder->mesh->create_secondary_mesh(has_flag(build_flags, TubeFlag::non_solid_secondary_mesh));
    set_mesh_reference(secondary_mesh.get());
}

}
