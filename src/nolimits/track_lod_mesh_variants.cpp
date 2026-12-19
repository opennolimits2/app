#include "nolimits/track_lod_mesh.hpp"

#include "nolimits/creation_mesh_builder_scope.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/profile_point.hpp"
#include "nolimits/rail_profile.hpp"
#include "nolimits/rail_profile_sweep.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/track_sky_light.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace nolimits {

namespace {

struct RailProfileScope {
    RailProfile profile;
};

struct ProfileMeshInput {
    void* material_loader = nullptr;
    void* material_cache = nullptr;
    Track const* track = nullptr;
    bool local_space = false;
    std::int32_t first_count = 0;
    std::int32_t second_count = 0;
    std::uint32_t color = 0;
    WearType wear_type = WearType::middle;
    double track_length = 0;
    double length = 0;
    double start_position = 0;
    double end_position = 0;
    double first_offset = 0;
    double second_offset = 0;
    std::uint32_t flags = 0;
    std::int32_t level = 0;
    MaterialTexturePath (*texture_path)(WearType, std::uint32_t) = nullptr;
};

void finish_profile_mesh(engine::IntrusivePointer<engine::RefObject>& material, std::unique_ptr<TrackLodMesh>& created, RailProfile& profile,
                         ProfileMeshInput const& input) {
    std::uint16_t const sky_varies =
        track_sky_light_varies(input.first_count, input.track, input.track_length, input.length, input.start_position, input.end_position);
    auto texture = input.texture_path(input.wear_type, input.color);
    if ((input.flags & 6U) != 0) {
        std::uint16_t const material_flags = (sky_varies | (((input.flags >> 1) & 1U) << 3)) | 0x40U;
        material = cached_file_material(input.material_cache, input.material_loader, nullptr, &texture,
                                        &material_flags);
    } else {
        std::uint16_t const material_flags = sky_varies;
        material = cached_colored_material(input.material_cache, input.material_loader, texture.wear_index, texture.adjusted_color,
                                           &material_flags);
    }
    CreationMeshBuilderScope scope;
    auto& builder = scope.builder;
    auto const profile_length = profile.closed_length();
    profile.sweep(&builder, material.get(), input.first_count, input.second_count, input.track, input.local_space,
                  ((input.flags >> 3) & 1U) != 0, ((input.flags >> 4) & 1U) != 0, true, nullptr, input.track_length, input.length,
                  input.start_position, input.end_position, input.first_offset, input.second_offset, profile_length);
    if (terrain_triangle_cache_size() >= 1) {
        builder.mesh->reorder_vertices_by_first_use();
    }
    created = std::make_unique<TrackLodMesh>();
    auto* const lod_mesh = created.get();
    lod_mesh->has_secondary_mesh = (input.flags & 1U) != 0;
    lod_mesh->mesh = builder.mesh;
    lod_mesh->add_reference(material.get());
    lod_mesh->level = input.level;
}

std::unique_ptr<TrackLodMesh> build_wooden_profile_mesh(ProfileMeshInput input, bool mirrored, WoodenProfileKind profile_kind) {
    input.track_length = input.track->trace_length(TrackTrace::center);
    auto const is_timberliner = profile_kind == WoodenProfileKind::timberliner;
    auto const s14 = is_timberliner ? 0.42545f : 0.4191f;
    auto const s9 = is_timberliner ? 0.49545002f : 0.4891f;
    auto const s15 = is_timberliner ? 0.70484996f : 0.6985f;
    auto const s8 = is_timberliner ? 0.27939996f : 0.2794f;
    engine::IntrusivePointer<engine::RefObject> material;
    std::unique_ptr<TrackLodMesh> created;
    RailProfileScope profile_scope;
    auto& profile = profile_scope.profile;
    auto const first_bias = 0.038f;
    auto const second_bias = 0.245f;
    auto const quarter = s8 + first_bias + second_bias;
    auto const scale_denominator = quarter + quarter;
    auto const profile_scale = 0.5 / static_cast<double>(scale_denominator);
    auto const outer_x = -s14;
    auto const texture_v = static_cast<float>(profile_scale * static_cast<double>(s8));
    profile.add_point({outer_x, first_bias}, {0.12207031f, texture_v}, 0.5F);
    auto const shoulder_x = profile_scale * 0x1.604188p-4 + 0.1220703125;
    auto const shoulder_y = -0.048f;
    auto const shoulder_u = static_cast<float>(shoulder_x);
    profile.add_point({outer_x, shoulder_y}, {shoulder_u, texture_v}, 0.4580078f);
    auto const inner_x = -s9;
    auto const rail_width = is_timberliner ? 0x1.acd9ep-3 : 0x1.acd9e4p-3;
    auto const rail_v = static_cast<float>(rail_width * profile_scale);
    profile.add_point({inner_x, shoulder_y}, {shoulder_u, rail_v}, 0.42773438f);
    auto const web_y = -0.245f;
    profile.add_point({inner_x, web_y}, {0.25f, rail_v}, 0.34179688f);
    auto const head_x = -s15;
    profile.add_point({head_x, web_y}, {0.25f, 0.0F}, 0.25f);
    profile.add_point({head_x, first_bias}, {0.12207031f, 0.0F}, 0.12207031f);
    auto const unit = s8 / 123.0F;
    auto const toe_x = -(unit * -44.0f + s15);
    auto const small_u = 0.024414062f;
    profile.add_point({toe_x, first_bias}, {small_u, 0.0F}, 0.07910156f);
    auto const toe_y = 0.048f;
    profile.add_point({toe_x, toe_y}, {small_u, 0.0F}, 0.078125f);
    auto const heel_x = -(unit * 24.0F + s14);
    profile.add_point({heel_x, toe_y}, {small_u, 0.0F}, 0.024414062f);
    profile.add_point({heel_x, first_bias}, {small_u, 0.0F}, 0.0234375f);
    profile.add_triangle(7, 6, 9);
    profile.add_triangle(7, 9, 8);
    profile.add_triangle(5, 2, 1);
    profile.add_triangle(5, 1, 0);
    profile.add_triangle(5, 4, 3);
    profile.add_triangle(5, 3, 2);
    profile.closing_texture_coordinate = 0;
    profile.prepare_edges(!mirrored, false);
    input.texture_path = &wooden_rail_texture_path;
    finish_profile_mesh(material, created, profile, input);
    return created;
}

std::unique_ptr<TrackLodMesh> build_ironhorse_profile_mesh(ProfileMeshInput input, bool mirrored) {
    input.track_length = input.track->trace_length(TrackTrace::center);
    engine::IntrusivePointer<engine::RefObject> material;
    std::unique_ptr<TrackLodMesh> created;
    RailProfileScope profile_scope;
    auto& profile = profile_scope.profile;
    constexpr std::array<std::array<float, 2>, 16> POINTS = {{
        {-0.7096125f, -0.293075f},
        {-0.7096125f, -0.28355f},
        {-0.6334125f, -0.28355f},
        {-0.6334125f, 0.03395f},
        {-0.7032625f, 0.03395f},
        {-0.7032625f, 0.053f},
        {-0.4365625f, 0.053f},
        {-0.4365625f, 0.043475f},
        {-0.4256875f, 0.043475f},
        {-0.4206875f, 0.038475f},
        {-0.4206875f, -0.037250005f},
        {-0.4256875f, -0.042250004f},
        {-0.5064125f, -0.042250004f},
        {-0.5064125f, -0.28355f},
        {-0.4302125f, -0.28355f},
        {-0.4302125f, -0.293075f},
    }};
    for (auto const& point : POINTS) {
        engine::Vector2<float> const position = {point[0], point[1]};
        engine::Vector2<float> const mapped_position = {0, 0};
        profile.add_point(position, mapped_position, 0.0F);
    }
    profile.add_triangle(1, 0, 2);
    profile.add_triangle(2, 0, 13);
    profile.add_triangle(13, 0, 15);
    profile.add_triangle(13, 15, 14);
    profile.add_triangle(3, 2, 13);
    profile.add_triangle(3, 13, 12);
    profile.add_triangle(5, 4, 3);
    profile.add_triangle(5, 3, 6);
    profile.add_triangle(6, 3, 7);
    profile.add_triangle(7, 3, 12);
    profile.add_triangle(8, 7, 12);
    profile.add_triangle(9, 8, 12);
    profile.add_triangle(10, 9, 12);
    profile.add_triangle(11, 10, 12);
    profile.assign_texture_coordinates(0.5F, 0x800);
    profile.prepare_edges(!mirrored, true);
    input.texture_path = &ironhorse_rail_texture_path;
    finish_profile_mesh(material, created, profile, input);
    return created;
}

}

std::unique_ptr<TrackLodMesh> build_track_lod_mesh_variant(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                               std::int32_t first_count, std::int32_t second_count, std::uint32_t color, WearType wear_type,
                                               double length, double start_position, double end_position, double first_offset,
                                               double second_offset, std::uint32_t* flags, bool mirrored, WoodenProfileKind profile_kind,
                                               std::int32_t level) {
    ProfileMeshInput const input = {.material_loader = material_loader,
                                    .material_cache = material_cache,
                                    .track = track,
                                    .local_space = local_space,
                                    .first_count = first_count,
                                    .second_count = second_count,
                                    .color = color,
                                    .wear_type = wear_type,
                                    .length = length,
                                    .start_position = start_position,
                                    .end_position = end_position,
                                    .first_offset = first_offset,
                                    .second_offset = second_offset,
                                    .flags = *flags,
                                    .level = level};
    if (profile_kind == WoodenProfileKind::rmc) {
        return build_ironhorse_profile_mesh(input, mirrored);
    }
    return build_wooden_profile_mesh(input, mirrored, profile_kind);
}

std::unique_ptr<TrackLodMesh> build_track_lod_mesh_scaled(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                              std::int32_t first_count, std::int32_t second_count, std::uint32_t color, WearType wear_type,
                                              double length, double start_position, double end_position, double first_offset,
                                              double second_offset, double first_scale, double second_scale, double third_scale,
                                              std::uint32_t* flags, std::int32_t level) {
    ProfileMeshInput input = {.material_loader = material_loader,
                              .material_cache = material_cache,
                              .track = track,
                              .local_space = local_space,
                              .first_count = first_count,
                              .second_count = second_count,
                              .color = color,
                              .wear_type = wear_type,
                              .length = length,
                              .start_position = start_position,
                              .end_position = end_position,
                              .first_offset = first_offset,
                              .second_offset = second_offset,
                              .flags = *flags,
                              .level = level};
    input.track_length = track->trace_length(TrackTrace::center);
    engine::IntrusivePointer<engine::RefObject> material;
    std::unique_ptr<TrackLodMesh> created;
    RailProfileScope profile_scope;
    auto& profile = profile_scope.profile;
    auto const diagonal = third_scale * 0x1.6a09e667f3bcdp-1;
    auto const negative_half_width = first_scale * -0.5;
    auto const near_height = static_cast<float>(negative_half_width + diagonal);
    auto const bottom = -static_cast<float>(second_scale);
    profile.add_point({near_height, bottom}, {0, 0}, 0.0F);
    auto const upper = static_cast<float>(diagonal - second_scale);
    auto const near_width = static_cast<float>(negative_half_width);
    profile.add_point({near_width, upper}, {0, 0}, 0.0F);
    auto const lower_diagonal = -static_cast<float>(diagonal);
    profile.add_point({near_width, lower_diagonal}, {0, 0}, 0.0F);
    profile.add_point({near_height, 0.0F}, {0, 0}, 0.0F);
    auto const half_width = first_scale * 0.5;
    auto const far_height = static_cast<float>(half_width - diagonal);
    profile.add_point({far_height, 0.0F}, {0, 0}, 0.0F);
    auto const far_width = static_cast<float>(half_width);
    profile.add_point({far_width, lower_diagonal}, {0, 0}, 0.0F);
    profile.add_point({far_width, upper}, {0, 0}, 0.0F);
    profile.add_point({far_height, bottom}, {0, 0}, 0.0F);
    profile.add_triangle(1, 0, 6);
    profile.add_triangle(6, 0, 7);
    profile.add_triangle(5, 2, 1);
    profile.add_triangle(5, 1, 6);
    profile.add_triangle(4, 3, 2);
    profile.add_triangle(4, 2, 5);
    profile.assign_texture_coordinates(0.5F, 0x400);
    profile.prepare_edges(false, false);
    input.texture_path = &monorail_rail_texture_path;
    finish_profile_mesh(material, created, profile, input);
    return created;
}

}
