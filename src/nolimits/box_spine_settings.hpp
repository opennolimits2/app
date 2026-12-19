#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct Track;
struct TrackSegmentBuildContext;

enum class SpineMaterialSource;

enum class BeamSpineShape {
    c_beam,
    mirrored_c_beam,
    i_beam,
};

struct BoxSpineSettings {
    bool start_cap = false;
    bool end_cap = false;
    bool extends_to_open_start = false;
    bool extends_to_open_end = false;
    bool second_material = false;
    bool single_spine = false;
    bool uniform_point_count = false;
    bool smooth_texture = false;
    bool local_space = false;
    bool with_secondary_mesh = false;
    bool mirrored = false;
    bool inverted = false;
    bool rounded_profile = false;
    bool inset = false;
    bool ignores_skew = false;
    bool even_segment_count = false;
    bool chamfered_profile = false;
    bool box_texture = false;
    bool linear_texture = false;
    bool beveled_corners = false;
    std::uint8_t variant = 0;
    std::uint8_t kind = 0;

    engine::IntrusivePointer<engine::RefObject> spine_material(void* first_source, void* second_source, Track const* track,
                                                           TrackSegmentBuildContext const* context, SpineMaterialSource source,
                                                           std::uint16_t options) const;
};

struct HardBoxSpineSettings {
    engine::IntrusivePointer<engine::RefObject> material;
    BoxSpineSettings settings;
    double profile_length = 0;
    double texture_length = 0;
};

struct RailRoadRailSettings {
    double rail_width = 0;
    double bed_width = 0;
    bool secondary_mesh = false;
    bool non_solid_secondary_mesh = false;
};
}
