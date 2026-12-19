#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "engine/shadow_manager.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/wooden_support_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <variant>
#include <vector>

namespace engine {
struct Octree;
struct OctreeNode;
}

namespace nolimits {
struct BentContext;
struct SupportBeam;
struct SupportNode;
struct SupportBeamFrames;
struct NLCoaster;
struct CustomTrack;
struct Terrain;
struct Track;

struct WoodMagicFundNode {
    engine::Vector3<float> position;
    float size;
    float heading;
};

enum class WoodMagicBeamNodePosition {
    tube_fraction = 1,
    meters_from_first_node = 2,
    meters_from_second_node = 3,
    meters_from_beam_start = 4,
    meters_from_beam_end = 5,
};

struct WoodMagicBeamNode {
    float position_on_tube;
    WoodMagicBeamNodePosition position_type;
    BeamNodeType node_type;
};

struct WoodMagicTubeProfile {
    std::array<float, 5> values;
};

enum class WoodMagicNodeType {
    fund_node,
    free_node,
    beam_node,
};

enum class WoodMagicDetail {
    full,
    simple_preview,
    unset,
};

struct WoodMagicTube {
    std::int32_t node1_index;
    std::int32_t node2_index;
    std::int32_t material;
    float width;
    WoodMagicTubeProfile profile;
    std::uint16_t flags;
    std::uint8_t marker;
    WoodMagicNodeType node1_type;
    WoodMagicNodeType node2_type;
    std::uint8_t used_beam_nodes;
    std::array<WoodMagicBeamNode, 5> beam_nodes;

    float relative_beam_node_position(WoodMagicBeamNode const& beam_node, SupportBeam* beam, SupportNode* first, SupportNode* second,
                                      SupportBeamFrames* frames) const;
};

struct WoodMagicCatwalk {
    std::int32_t first_frame;
    std::int32_t second_frame;
    float start;
    float length;
    std::int32_t material;
    std::uint16_t flags;
};

struct WoodMagicBeamNodeReference {
    std::int32_t tube_index;
    std::int32_t beam_node_index;
};

struct WoodMagicBraceEnd {
    float length;
    engine::Vector3<float> position;
};

struct WoodMagicTwoPostShape {
    std::array<engine::Vector3<float>, 2> points;
};

struct WoodMagicBraceShape {
    std::array<engine::Vector3<float>, 3> points;
    float brace_position;
};

struct WoodMagicRaisedBraceShape {
    std::array<engine::Vector3<float>, 3> points;
    float brace_position;
    engine::Vector3<float> brace_top;
};

struct WoodMagicBeamShape {
    std::array<engine::Vector3<float>, 4> points;
    float beam_offset;
};

struct WoodMagicDoubleBraceShape {
    std::array<engine::Vector3<float>, 4> points;
    float profile_size;
    std::array<float, 2> profile_ends;
    std::array<float, 2> beam_positions;
};

struct WoodMagicTowerShape {
    std::array<engine::Vector3<float>, 8> points;
    float brace_position;
    float lift;
    float side_offset;
};

struct WoodMagicHalfTowerShape {
    std::array<engine::Vector3<float>, 7> points;
    float brace_position;
    float lift;
    float brace_length;
    float side_offset;
};

struct WoodMagicFourPostShape {
    std::array<engine::Vector3<float>, 4> points;
};

using WoodMagicBentShape = std::variant<std::monostate, WoodMagicTwoPostShape, WoodMagicBraceShape, WoodMagicRaisedBraceShape, WoodMagicBeamShape,
                                        WoodMagicDoubleBraceShape, WoodMagicTowerShape, WoodMagicHalfTowerShape, WoodMagicFourPostShape>;

struct WoodMagicChord {
    std::int32_t node;
    bool is_path_end;
    bool connection_blocked;
};

struct WoodMagicChordSet {
    bool used;
    float angle;
    std::array<WoodMagicChord, 0xa7> chords;

    void reset_wood_chord_set();
    WoodMagicChord const& chord_at(std::int32_t index) const;
};

constexpr std::size_t CHORD_LEVELS = 5;

using ChordLevels = std::array<WoodMagicChordSet, CHORD_LEVELS>;

struct WoodMagicLegGeometry {
    double first;
    double second;
    double third;
    double fourth;
};

struct WoodSegmentOptions {
    std::uint32_t handrails_color;
    std::uint32_t catwalk_color;
    WoodenBentSpacing bent_spacing;
    bool station_flag;
    bool left_handrails;
    bool right_handrails;
    bool left_catwalks;
    bool right_catwalks;
    bool enable_supports;
    bool left_wide_supports;
    bool right_wide_supports;
    bool overridden;
    bool collision_detection;
    bool catwalk_color_overridden;
    bool handrails_color_overridden;
};

struct WoodSection {
    WoodSegmentOptions options{};
    TrackRanges ranges;
};

struct WoodMagic {
    virtual ~WoodMagic() = default;
    virtual void refresh(WoodenSupportBuildMode mode, WoodenSupportBuildStyle style, NLCoaster* coaster, Terrain* new_terrain) = 0;
};

struct WoodMagicElements {
    std::vector<WoodMagicFundNode> funds;
    std::vector<engine::Vector3<float>> nodes;
    std::vector<WoodMagicTube> tubes;
    std::vector<WoodMagicCatwalk> catwalks;
    std::vector<StepCoord> connectors;
    std::vector<WoodMagicBeamNodeReference> beam_node_references;
};

inline double wood_magic_collision_distance = 0.0;

WoodMagicTube& append_wood_default_tube(std::vector<WoodMagicTube>& tubes);

std::int32_t& wood_magic_track_index();
double& wood_magic_track_length();
inline bool wood_magic_track_closed = false;
}
