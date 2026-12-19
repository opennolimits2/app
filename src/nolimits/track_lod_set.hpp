#pragma once

#include "engine/flags.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/box_spine_settings.hpp"
#include "nolimits/creation_mesh.hpp"
#include "nolimits/track_lod_mesh.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
struct PathTable;
struct TrackSegmentBuildContext;
struct BoxSpineSettings;

struct TrackLodSet {
    std::array<std::array<std::unique_ptr<TrackLodMesh>, track_lod_level_count>, track_lod_slot_count> slots = {};
    engine::IntrusivePointer<engine::RefObject> shared;
    std::int32_t slot_count = 0;
    bool movable_branch = false;

    engine::RefObject* shared_object() const;
    void place(std::size_t level, std::unique_ptr<TrackLodMesh> mesh);
    void merge_duplicate_slots();
    void create_module_elements(engine::JobState* job_state, PathTable* table);
    void add_profile_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                          bool mirrored, WoodenProfileKind kind, double length, double start_position, double end_position);
    void add_stepped_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context, double length,
                          double start_position, double end_position);
    void add_tube_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                       TubeFlag* flags, double length, double start_position, double end_position, float radius, float width,
                       float third_scale, double fourth_scale, double fifth_scale);
    void add_beam_box_spine_lods(void* first_source, void* second_source, Track const* track, TrackSegmentBuildContext const* context,
                                 BoxSpineSettings const* settings, BeamSpineShape shape, double length, double start_position, double end_position,
                                 double edge_trim, double width, double height, double wall_thickness, double lateral_offset, double vertical_offset);
    explicit TrackLodSet(bool for_movable_branch);
    ~TrackLodSet();
    TrackLodSet(TrackLodSet const&) = delete;
    TrackLodSet& operator=(TrackLodSet const&) = delete;
};
}
