#pragma once

#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/wear_type.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine {

struct JobState;

}

namespace nolimits {

struct PathTable;
struct Track;
struct TrackSegmentBuildContext;
struct BoxSpineSettings;

enum class WoodenProfileKind {
    standard,
    timberliner,
    rmc,
};

enum class TubeFlag {
    secondary_mesh = 1u << 0,
    textured_with_height_map = 1u << 1,
    textured = 1u << 2,
    start_cap = 1u << 3,
    end_cap = 1u << 4,
    mirrored_rail = 1u << 5,
    rail = 1u << 6,
    spine = 1u << 7,
    mirrored_four_dimensional_rail = 1u << 8,
    four_dimensional_rail = 1u << 9,
    offset_ramp_at_start = 1u << 10,
    offset_ramp_at_end = 1u << 11,
    x_rail = 1u << 12,
    mirrors_profile = 1u << 13,
    rollbob_rail_texture = 1u << 15,
    non_solid_secondary_mesh = 1u << 16,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::TubeFlag> = true;

namespace nolimits {

struct TrackLodMesh {
    engine::IntrusivePointer<CreationMesh> mesh;
    std::vector<engine::IntrusivePointer<engine::RefObject>> references;
    std::int32_t level = 0;
    bool has_secondary_mesh = false;

    TrackLodMesh() = default;
    TrackLodMesh(TrackLodMesh const&) = delete;
    TrackLodMesh& operator=(TrackLodMesh const&) = delete;
    void add_reference(engine::RefObject* reference);
    bool can_merge(TrackLodMesh const* other) const;
    void merge(TrackLodMesh const* other);
    void assign_mesh(CreationMesh* new_mesh) {
        if (mesh.get() != new_mesh) {
            mesh = engine::IntrusivePointer<CreationMesh>::retained(new_mesh);
        }
    }
};

inline constexpr std::size_t track_lod_slot_count = 8;
inline constexpr std::size_t track_lod_level_count = 4;

std::unique_ptr<TrackLodMesh> build_track_lod_mesh(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                       std::int32_t circle_segment_count, std::int32_t step_count, std::int32_t group_step_count,
                                       std::uint32_t color, double length, double start_position, double end_position, double first_offset,
                                       double second_offset, float radius, float width, float third_scale, WearType wear_type,
                                       std::uint8_t rail_type, TubeFlag* flags, double fourth_scale, std::int32_t repeat_count,
                                       std::int32_t level);

std::unique_ptr<TrackLodMesh> build_track_lod_mesh_variant(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                               std::int32_t first_count, std::int32_t second_count, std::uint32_t color, WearType wear_type,
                                               double length, double start_position, double end_position, double first_offset,
                                               double second_offset, std::uint32_t* flags, bool mirrored, WoodenProfileKind profile_kind,
                                               std::int32_t level);

std::unique_ptr<TrackLodMesh> build_track_lod_mesh_scaled(void* material_loader, void* material_cache, Track const* track, bool local_space,
                                              std::int32_t first_count, std::int32_t second_count, std::uint32_t color, WearType wear_type,
                                              double length, double start_position, double end_position, double first_offset,
                                              double second_offset, double first_scale, double second_scale, double third_scale,
                                              std::uint32_t* flags, std::int32_t level);

}
