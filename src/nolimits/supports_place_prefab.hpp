#pragma once

#include "engine/matrix.hpp"
#include "engine/vector.hpp"

#include "nolimits/rail_connector_placement_type.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/supports.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {

struct CustomTrack;
struct Segment;
struct TrackStyle;
struct SupportBeam;
struct SupportBeamNode;
struct SupportRailConnector;
struct SupportRailNode;
struct SupportFooterNode;
struct SupportFreeNode;
struct SupportNode;
struct SupportPrefab;
struct SupportTrackPoint;
struct Supports;
struct Terrain;

struct SpineProperties {
    RailConnectorPlacementType kind;
    bool applied;
};

struct Placement {
    Supports* supports;
    SupportPrefab const* prefab;
    engine::Matrix4x3rm<double> const* frame;
    CustomTrack* track;
    TrackStyle* track_style;
    Segment* segment;
    double const* step_coord;
    Terrain* terrain;
    std::uint32_t placement_value;
    std::uint32_t color;
    SupportTrackPoint* point;
    bool dims_tunnel;
    bool inverted;
    bool style_query;
    SupportFlag beam_flags;
    std::int32_t first_variant;
    std::int32_t second_variant;
    std::int32_t third_variant;
    double frame_yaw;

    std::int32_t add_prefab_object() const;
    SupportRailConnector* add_connector(std::int32_t prefab_index, std::int32_t kind, float size) const;
    engine::Vector3<float> node_position(SupportNode* node) const;
    bool rail_nodes_flipped() const;
    SupportFooterNode* add_footer(std::int32_t prefab_index, engine::Vector3<float> const& position, FooterType footer_type, float rotation,
                                    float height_offset) const;
    SupportBeam* add_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, float size) const;
    SupportRailConnector* add_connector_with_properties(std::int32_t prefab_index, std::int32_t kind, std::uint32_t properties, float size) const;
    SupportBeam* add_typed_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type, SupportFlag extra_flags,
                                  float width, float height, float roll) const;
    SupportBeam* add_beam_with_flags(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type, SupportFlag flags,
                                       float width, float height, float roll) const;

    double track_default_distance() const;
    SpineProperties apply_spine_properties(SupportRailConnector* connector) const;
    SupportBeam* add_sized_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type, SupportFlag flags, float width,
                                  float height, float roll) const;

    struct TwistedNinetyShape;
    struct TrackDoubleShape;

    void place_twisted_180_degrees() const;
    void place_dive_arc_type_a() const;
    void place_dive_double() const;
    void place_looping_box() const;
    void place_track_default_single() const;
    void place_corkscrew_single() const;
    void place_corkscrew_lift_hill() const;
    void place_giga_box_single() const;
    void place_giga_box_double() const;
    void place_giga_box_90_degrees_a() const;
    void place_giga_box_90_degrees_b() const;
    void place_giga_box_90_degrees_c() const;
    void place_twisted_arc() const;
    void place_twisted_single() const;
    void place_twisted_double() const;
    void place_dive_arc_type_b() const;
    void place_four_d_single() const;
    void place_four_d_180_degrees() const;
    void place_four_d_structure_a() const;
    void place_four_d_structure_b() const;
    void place_suspended_single() const;
    void place_suspended_double() const;
    void place_suspended_90_degrees() const;
    void place_inverted_catwalk_frame() const;
    void place_rollbob_simple() const;
    void place_four_d_90_degrees() const;
    void place_twisted_90_degrees(TwistedNinetyShape const& shape) const;
    void place_track_default_double(TrackDoubleShape const& shape) const;

private:
    double giga_straight_distance() const;
    double giga_corner_distance() const;
    double suspended_distance() const;
    double four_d_distance() const;
    static SupportFlag giga_properties_flags();
    std::int32_t add_structure_braces(SupportRailConnector* connector, std::int32_t prefab_index, SupportFlag braced_flags) const;
};

inline constexpr double QUARTER_TURN = 1.5707963705062866;
inline constexpr float FOOTER_HEIGHT_OFFSET = 0.3f;
inline constexpr double TWISTED_180_DEFAULT_DISTANCE = 0.762;
inline constexpr float TWISTED_90_DEFAULT_SIZE = 0.7620000243186951f;
inline constexpr float GENERATED_GROUND_DECAY = -0.36397022008895874f;
inline constexpr float GENERATED_GROUND_SPAN = 20.0f;
inline constexpr float BEAM_NODE_MARGIN = 0.8f;
inline constexpr float BEAM_NODE_TRAILING_MARGIN = 1.0f;
inline constexpr float BEAM_NODE_SPACING = 12.0f;
inline constexpr std::array<double, 5> TWISTED_180_DISTANCES = {
    0.4064, 0.508, 0x1.381d7dbf487fcp-1,
    0.9144, 1.0668,
};

inline constexpr std::array<float, 4> DIVE_SIZES = {
    0.508f, 0.6096f, 0.9144f, 1.0668f,
};
inline constexpr std::array<float, 5> TWISTED_90_SIZES = {0.40639999508857727f, 0.5080000162124634f, 0.6096000075340271f, 0.9143999814987183f,
                                                    1.0667999982833862f};

}
