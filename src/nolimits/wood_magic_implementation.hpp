#pragma once

#include "engine/bounding_volume.hpp"
#include "engine/game_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/shadow_manager.hpp"
#include "engine/vector.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/wood_magic.hpp"
#include "nolimits/wood_magic_bent.hpp"
#include "nolimits/wood_magic_collision_object.hpp"
#include "nolimits/wooden_support_options.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
struct BentContext;
struct SupportBeam;
struct SupportNode;
struct Terrain;

struct WoodMagicImplementation : WoodMagic {
    using AttachChord = void (WoodMagicImplementation::*)(std::int32_t, float, float, float, std::int32_t, WoodMagicChordSet const*, WoodMagicChordSet*);

    CustomTrack* track;
    Terrain* terrain;
    WoodMagicDetail simple_mode;
    bool catwalk_mode;
    bool collision_checks;
    WoodenSupportBuildStyle build_style;
    bool closed_circuit;
    std::uint32_t handrails_color;
    std::uint32_t catwalk_color;
    float maximum_leg_length;
    float minimum_leg_length;
    float ground_clearance;
    float bent_distance_scale;
    float first_gap;
    float second_gap;
    float third_gap;
    float post_width;
    float post_depth;
    float lean;
    bool thick_posts;
    bool unpainted;
    bool ignore_water_level = false;
    float step;
    float spacing;
    std::array<std::int32_t, 6> left_chord_layout;
    std::array<std::int32_t, 6> right_chord_layout;
    double collision_segment_length;
    float track_box_height;
    float box_bottom_margin;
    float station_half_width;
    float station_box_height;
    float leg_profile_end;
    WoodMagicElements elements;
    std::vector<WoodMagicBent> bents;
    std::vector<WoodSection> sections;
    std::vector<std::int32_t> remap;
    std::vector<std::uint8_t> used_flags;
    std::unique_ptr<engine::Octree> collision_octree;
    engine::IntrusivePointer<WoodMagicCollisionObject> free_collision_objects;
    engine::IntrusivePointer<WoodMagicCollisionObject> used_collision_objects;
    bool ground_path_disabled;
    bool pending_profile_set;
    WoodMagicTubeProfile pending_profile;

    WoodMagicImplementation();
    ~WoodMagicImplementation() override;
    void recycle_collision_objects();
    engine::IntrusivePointer<WoodMagicCollisionObject> acquire_collision_object();
    bool options_differ(WoodSegmentOptions const* first, WoodSegmentOptions const* second) const;
    void build_collision_octree(NLCoaster* coaster);
    void build_sections();
    void build_trace_maps();
    void place_tubes();
    void smooth_tubes();
    void build_tubes();
    void create_beams();
    void refresh(WoodenSupportBuildMode mode, WoodenSupportBuildStyle style, NLCoaster* coaster, Terrain* new_terrain) override;
    std::int32_t add_fund_node(engine::Vector3<float> const* position, float heading, float size);
    std::int32_t add_node(engine::Vector3<float> const* position);
    void add_connector(StepCoord connector);
    std::int32_t add_beam_node(std::int32_t tube_index, float position_on_tube, WoodMagicBeamNodePosition position_type, BeamNodeType node_type);
    std::int32_t add_catwalk(float start, float length, std::int32_t first_frame, std::int32_t second_frame, std::int32_t ramp_flag,
                             std::int32_t flag_bits, std::int32_t material);
    engine::Vector3<float>* node_at(std::int32_t index);
    WoodMagicFundNode* fund_node_at(std::int32_t index);
    engine::Vector3<float> node_position(WoodMagicNodeType type, std::int32_t index);
    engine::Vector3<float> beam_node_position(std::int32_t index);
    float bent_heading(std::int32_t index) const;
    engine::Vector3<float> bent_post_position(WoodMagicBent const* bent) const;
    void compute_brace_end(float* length, engine::Vector3<float>* position, engine::Vector3<float> const* base, engine::Vector3<float> const* direction,
                           float angle, float tilt, float height, float floor) const;
    void place_brace_ends(WoodMagicBent* bent, engine::Vector3<float> const* first, engine::Vector3<float> const* second, std::int32_t suppress,
                          float angle, float front_height, float back_height, float floor) const;
    void place_leg_ends(WoodMagicBent* bent, std::int32_t front_enabled, std::int32_t back_enabled, engine::Vector3<float> const* first,
                        engine::Vector3<float> const* second, std::int32_t use_arguments, float depth, float width, float lean) const;
    void compute_leg_geometry(WoodMagicLegGeometry* geometry, std::int32_t include_complement, std::int32_t include_height, float angle,
                              double limit) const;
    void compact_fund_nodes();
    void compact_nodes();
    void add_node_tube(std::int32_t slim_first, std::int32_t first_node, std::int32_t second_node, std::int32_t slim_second,
                       WoodSection const* section);
    std::int32_t add_tube(float width, std::int32_t bent_index, std::int32_t base_flags, WoodMagicNodeType first_type, std::int32_t first_node,
                          WoodMagicNodeType second_type, std::int32_t second_node, std::int32_t marker, std::uint32_t option_flags,
                          bool extra_a, bool extra_b, bool extra_c);
    void attach_left_chord(std::int32_t bent_index, float x, float z, float heading, std::int32_t mode, WoodMagicChordSet const* chords,
                           WoodMagicChordSet* result);
    void attach_right_chord(std::int32_t bent_index, float x, float z, float heading, std::int32_t mode, WoodMagicChordSet const* chords,
                            WoodMagicChordSet* result);
    void drop_chord_to_ground(std::int32_t bent_index, float x, float z, std::int32_t lanes, float heading, bool left_side,
                              engine::Vector3<float> const* direction, WoodMagicChordSet const* chords, WoodMagicChordSet* result);
    void add_cross_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                         std::int32_t mode);
    void add_sloped_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                          std::int32_t direction, std::int32_t mode);
    void connect_chords(std::int32_t bent_index, std::int32_t first_index, std::int32_t second_index, WoodMagicChordSet const* first,
                        WoodMagicChordSet const* second, std::int32_t direction, std::int32_t unused_register, std::uint8_t unused_stack,
                        std::uint32_t option_flags);
    void add_leg_brace(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                       std::uint32_t option_flags);
    void add_leg_brace_pair(std::int32_t bent_index, std::int32_t index, WoodMagicChordSet const* first, WoodMagicChordSet const* second,
                            std::uint32_t option_flags, std::int32_t mode);
    void connect_bents();
    std::int32_t add_foot_node(std::int32_t bent_index, WoodMagicBent const* bent, std::int32_t const* node_index, std::int32_t on_right_side, float heading,
                               float size, double angle_degrees);
    void add_chord_path(std::int32_t bent_index, WoodMagicChordSet* chords, std::int32_t start_flag, float const* offset, std::int32_t node,
                        std::int32_t node_connectable, std::int32_t end_node, float heading, float size, bool end_node_connectable, std::int64_t last_node,
                        bool last_node_connectable);
    void attach_chord(std::array<std::int32_t, 6> const& layout, std::int32_t bent_index, float x, float z, float heading, std::int32_t mode,
                      WoodMagicChordSet const* chords, WoodMagicChordSet* result);
    void set_pending_profile(float first, float second, float third, float fourth, float fifth);
    void append_beam_tube(std::int32_t first_node, std::int32_t second_node);
    void build_bent(BentContext const& context);
    std::int32_t add_lowered_rail_node(std::int32_t rail);
    void attach_wide_supports(BentContext const& context, WoodSegmentOptions const& options, std::int32_t& left_legs, std::int32_t& right_legs);
    void add_catwalk_end(WoodMagicBraceEnd const& end, bool enabled, WoodSegmentOptions const& options, std::int32_t& node, float& length,
                         std::int32_t& continued);
    void set_profile(float first, float second, float third, float fourth, float fifth);
    void set_post_profile(float size);
    std::int32_t append_tube(WoodMagicNodeType first_type, std::int32_t first_node, WoodMagicNodeType second_type, std::int32_t second_node,
                             std::uint8_t marker, std::uint16_t flags, float width, std::int32_t material = -1);
    void add_post_chord_path(std::int32_t bent_index, WoodMagicChordSet* chords, std::int32_t node, std::int32_t target, std::int32_t rail,
                             float heading);
    void build_two_post_bent(BentContext const& context, WoodMagicTwoPostShape const& shape);
    void build_brace_bent(BentContext const& context, WoodMagicBraceShape const& shape);
    void build_raised_brace_bent(BentContext const& context, WoodMagicRaisedBraceShape const& shape);
    void build_beam_bent(BentContext const& context, WoodMagicBeamShape const& shape);
    void set_double_brace_profile(float post_size, float fourth, float fifth);
    void build_double_brace_bent(BentContext const& context, WoodMagicDoubleBraceShape const& shape);
    void add_side_post(BentContext const& context, engine::Vector3<float> const& side, float lift, WoodMagicChordSet* chords, std::int32_t post);
    void build_tower_bent(BentContext const& context, WoodMagicTowerShape const& shape);
    void build_half_tower_bent(BentContext const& context, WoodMagicHalfTowerShape const& shape);
    void build_four_post_bent(BentContext const& context, WoodMagicFourPostShape const& shape);
    void drop_side_to_ground(BentContext const& context, ChordLevels& levels, bool left_side);
    void attach_side_chords(BentContext const& context, ChordLevels& levels, bool outward, AttachChord attach);

    template <typename Element>
    static Element* checked_generated_node(std::vector<std::unique_ptr<Element>> const& nodes, std::uint64_t index);
    static SupportNode* node_of_beam_reference(std::vector<WoodMagicBeamNodeReference> const& references, std::vector<SupportBeam*> const& created_beams,
                                                 std::int32_t reference_index);
    static SupportFlag generated_flags(std::uint16_t tube_flags, std::int32_t level_of_detail, SupportFlag shifted_mask);
    static float clamped_relative_position(float relative_position);
};
}
