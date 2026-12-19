#pragma once

#include "engine/entity.hpp"
#include "engine/flags.hpp"
#include "engine/matrix.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/support_handle_type.hpp"
#include "nolimits/support_flags.hpp"
#include "nolimits/support_footer.hpp"
#include "nolimits/support_template_or_prefab.hpp"
#include "nolimits/supports_buffer.hpp"
#include "nolimits/wooden_support_options.hpp"
#include "engine/vector.hpp"
#include "engine/allege.hpp"
#include "nolimits/beam_node_type.hpp"
#include "nolimits/beam_profile.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/supports_owning_multi_object_pick_object.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/support_handle.hpp"
#include "nolimits/selectable_support_component.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct CoasterStyleSettings;
struct FinalRenderModule;
struct Segment;
struct NLCoaster;
struct PathTable;
struct Track;
struct SegmentQuadBatch;
struct StationLayout;
struct WallGraph;
struct FooterNode;
struct BeamNode;
struct ColorableSupportComponent;
struct CustomTrack;
struct SupportNode;
struct Supports;
struct SupportBeam;
struct SupportBeamNode;
struct SupportFooterNode;
struct SupportFreeNode;
struct SupportNodeIterator;
struct SupportRailConnector;
struct SupportRailNode;
struct WoodMagicImplementation;
struct SupportPrefab;
struct SupportTrackPoint;
struct Terrain;
struct SupportHandle;

struct SupportBeamFrames {
    engine::Matrix4x3rm<float> start_frame;
    engine::Matrix4x3rm<float> end_frame;
    engine::Vector3<float> direction;
};

void beam_frame(engine::Vector3<float> const& start, engine::Vector3<float> const& end, bool absolute_roll, engine::Matrix4x3rm<float>& frame,
                engine::Vector3<float>& local_end, float roll);

float normalized_cross(engine::Vector3<float>& result, engine::Vector3<float> const& first, engine::Vector3<float> const& second);

struct SelectableSupportComponent;

struct SupportNode : Support {
    SupportNode const* query_as_node() const override;
    virtual SupportFooterNode const* query_as_footer_node() const;
    virtual SupportFreeNode const* query_as_free_node() const;
    virtual SupportRailNode const* query_as_rail_node() const;
    virtual SupportBeamNode const* query_as_beam_node() const;
    virtual engine::Vector3<float> position(SupportBeamFrames* frames) const = 0;

    std::int32_t attached_beam_count() const;
    SupportBeam* attached_beam(std::int32_t index) const;
    void attach_beam_to_cache(SupportBeam* beam);
    Support* dependency_key();
    bool is_known_node() const;
    Support* const* find_node_dependency(Support* const* first, Support* const* last) const;
    float node_distance(SupportNode* second, SupportBeamFrames* frames) const;

    SupportBeam* cache_first_attached_beam = nullptr;
};

struct SupportFreeNode : SupportNode, SelectableSupportComponent, PrefabSupportComponent {
    SupportFreeNode(Supports* supports, engine::Vector3<float> const& position);
    SelectableSupportComponent const* query_selectable_component() const override;
    SupportFreeNode const* query_as_free_node() const override;
    engine::Vector3<float> position(SupportBeamFrames* frames) const override;
    Support const* as_support() const override;

    void set_position(engine::Vector3<float> const& position);
    void export_xml(std::map<void const*, std::string>& identifiers, engine::XMLTagElement* parent);

    engine::Vector3<float> free_position;
    Supports* owner_supports = nullptr;
};

struct SupportFooterNode : SupportNode, SelectableSupportComponent, ColorableSupportComponent, PrefabSupportComponent {
    SupportFooterNode(Supports* supports, engine::Vector3<float> const& position, FooterType type, FooterConnectionStyle style, std::uint32_t color,
                        SupportFlag node_flags, float angle, float offset);
    SelectableSupportComponent const* query_selectable_component() const override;
    ColorableSupportComponent const* query_colorable_component() const override;
    SupportFooterNode const* query_as_footer_node() const override;
    engine::Vector3<float> position(SupportBeamFrames* frames) const override;
    Support const* as_support() const override;

    void update_placement();
    void set_height_offset(float offset);
    void set_rotation(float angle);
    void set_footer_type(FooterType type);
    void set_connection_style(FooterConnectionStyle style);
    void set_position(engine::Vector3<float> const& position);
    float ground_state(Terrain const* terrain, bool* above_ground, float* ground_height) const;
    void refresh_placed_frame();
    void export_xml(std::map<void const*, std::string>& identifiers, engine::XMLTagElement* parent);

    Supports* owner_supports = nullptr;
    engine::Vector3<float> footer_position;
    engine::Vector3<float> placed_position;
    engine::Matrix4x3rm<float> frame;
    float rotation = 0;
    float height_offset = 0;
    float ground_height = 0;
    FooterType footer_type = FooterType::steel_box;
    FooterConnectionStyle connection_style = FooterConnectionStyle::simple;
    bool above_ground = true;
};

struct FooterNodeMementoPayload;

template <typename Payload>
struct PickMemento;

struct SupportBeamNode : SupportNode, SelectableSupportComponent {
    SupportBeamNode(float position, BeamNodeType type);
    SelectableSupportComponent const* query_selectable_component() const override;
    SupportBeamNode const* query_as_beam_node() const override;
    engine::Vector3<float> position(SupportBeamFrames* frames) const override;
    Support const* as_support() const override;

    void set_node_type(BeamNodeType type);
    void set_relative_position(float new_relative_position);
    void mark_nodes_changed() const;

    SupportBeam* owner_beam = nullptr;
    float relative_position = 0;
    BeamNodeType node_type = BeamNodeType::standard_node;
};

struct SupportRailNode : SupportNode {
    SelectableSupportComponent const* query_selectable_component() const override;
    ColorableSupportComponent const* query_colorable_component() const override;
    SupportRailNode const* query_as_rail_node() const override;
    engine::Vector3<float> position(SupportBeamFrames* frames) const override;

    void set_positions(engine::Vector3<float> const* rail, engine::Vector3<float> const* secondary, bool ignores_rail_direction, bool has_support_line);
    void set_positions_from_doubles(engine::Vector3<double> const* rail, engine::Vector3<double> const* secondary, bool ignores_rail_direction, bool has_support_line);
    void set_positions_from_double_secondary(engine::Vector3<float> const* rail, engine::Vector3<double> const* secondary, bool ignores_rail_direction, bool has_support_line);
    void set_positions_from_double_rail(engine::Vector3<double> const* rail, engine::Vector3<float> const* secondary, bool ignores_rail_direction, bool has_support_line);
    Segment* owner_segment() const;

    SupportRailConnector const* owner_rail_connector = nullptr;
    engine::Vector3<float> rail_position;
    engine::Vector3<float> secondary_position;
    bool ignores_rail_direction = false;
    bool has_support_line = true;
};

enum class BeamEndPositions {
    none,
    leading_point,
    trailing_point,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::BeamEndPositions> = true;

namespace nolimits {

struct SupportBeam : Support, SelectableSupportComponent, ColorableSupportComponent, PrefabSupportComponent {
    SupportBeam(Supports* supports, SupportNode* start, SupportNode* end, BeamType beam_type, engine::Vector2<float> const* beam_size,
                  SupportFlag const* beam_flags, std::uint32_t color, float beam_roll);
    ~SupportBeam() override;
    SelectableSupportComponent const* query_selectable_component() const override;
    ColorableSupportComponent const* query_colorable_component() const override;
    SupportBeam const* query_as_beam() const override;
    Support const* as_support() const override;
    void set_prefab_index(std::int32_t index) override;
    void clear_prefab_index() override;

    void set_owner_supports(Supports* supports);
    void insert_beam_node(std::int32_t index, std::unique_ptr<SupportBeamNode> node);
    BeamEndPositions end_positions(engine::Vector3<float>& start, engine::Vector3<float>& end, SupportBeamFrames* frames, engine::Vector3<float>* raw_start,
                               engine::Vector3<float>* raw_end) const;
    float diameter() const;
    engine::Vector2<float> dimensions() const;
    float length() const;
    float closest_relative_position(engine::Vector3<float> const& point) const;
    void frame_at(float relative_position, engine::Matrix4x3rm<float>& frame, SupportBeamFrames* frames) const;
    void set_offsets(float offset_x, float offset_y, float start_height, float end_height);
    void set_roll(float angle);
    void deselect_beam_nodes();
    void update_chain_length();
    std::unique_ptr<SupportBeamNode> remove_beam_node_at(std::int32_t index);
    void delete_beam_node_at(std::int32_t index);
    std::int32_t add_beam_node(float relative_position, BeamNodeType node_type);
    void insert_new_beam_node(std::int32_t index, float relative_position, BeamNodeType node_type);

    Supports* owner_supports = nullptr;
    SupportNode* start_node = nullptr;
    SupportNode* end_node = nullptr;
    std::vector<std::unique_ptr<SupportBeamNode>> beam_nodes;
    engine::IntrusivePointer<engine::RefObject> pick_object;
    engine::IntrusivePointer<engine::RefObject> second_pick_object;
    SupportBeam* cache_next_attached_beam_at_start_node = nullptr;
    SupportBeam* cache_next_attached_beam_at_end_node = nullptr;
    std::uint64_t beam_number = 0;
    engine::Vector2<float> size;
    float roll = 0;
    engine::Vector2<float> offset;
    float start_height_offset = 0;
    float end_height_offset = 0;
    float start_extension = 0;
    float end_extension = 0;
    float accumulated_length = 0;
    float merge_deviation = 0;
    std::int32_t cache_index = -1;
    BeamType type = BeamType::none;
    void create_pick_object();
};

struct SupportNodeIterator {
    virtual ~SupportNodeIterator() = default;
    virtual void visit(SupportNode* node) const = 0;

    void visit_rail_nodes(SupportRailConnector* connector) const;
    void visit_pick_object_nodes(engine::RefObject* pick) const;
    void visit_track_nodes(NLCoaster* coaster) const;
};

using OwnedSupportBeam = std::unique_ptr<SupportBeam>;
using OwnedFreeNode = std::unique_ptr<SupportFreeNode>;
using OwnedFooterNode = std::unique_ptr<SupportFooterNode>;
using OwnedRailConnector = std::unique_ptr<SupportRailConnector>;

struct SupportsGeneratedObject {
    engine::IntrusivePointer<engine::RefObject> object;
    SupportTemplateType type = SupportTemplateType::none;
};

struct Supports {
    NLCoaster* coaster = nullptr;
    engine::IntrusivePointer<SupportsOwningMultiObjectPickObject> free_nodes_pick_object;
    std::vector<std::unique_ptr<SupportFreeNode>> free_nodes;
    engine::IntrusivePointer<SupportsOwningMultiObjectPickObject> beams_pick_object;
    std::vector<std::unique_ptr<SupportBeam>> beams;
    engine::IntrusivePointer<SupportsOwningMultiObjectPickObject> footer_nodes_pick_object;
    std::vector<std::unique_ptr<SupportFooterNode>> footer_nodes;
    std::vector<engine::IntrusivePointer<engine::RefObject>> pick_objects;
    std::vector<SupportsGeneratedObject> generated_objects;
    std::vector<std::unique_ptr<SupportFooterNode>> generated_footer_nodes;
    std::vector<std::unique_ptr<SupportRailConnector>> attachments;
    std::vector<std::unique_ptr<SupportFreeNode>> generated_free_nodes;
    std::vector<std::unique_ptr<SupportBeam>> generated_beams;
    WoodenSupportOptions options;
    std::shared_ptr<WoodMagicImplementation> wood_magic;
    double joint_angle_limit = 0;
    std::int32_t current_cache_index = -1;
    bool attached_beams_cache_valid = false;

    Supports();
    Supports(Supports const&) = delete;
    Supports& operator=(Supports const&) = delete;
    ~Supports();
    void insert_free_node(std::int32_t index, engine::Vector3<float> const& position, SupportFlag const& flags);
    void insert_footer_node(std::int32_t index, engine::Vector3<float> const& position, FooterType type, FooterConnectionStyle style, std::uint32_t color,
                            SupportFlag const& flags, float rotation, float height_offset);
    void update_beam_chains();
    bool rebuild_prefab_parts(engine::JobState& job_state, Terrain* terrain);
    std::size_t add_generated_object(SupportTemplateType type, engine::RefObject* object);
    SupportFreeNode* add_generated_free_node(std::int32_t prefab_index, engine::Vector3<float> const* position);
    SupportFooterNode* add_generated_footer_node(std::int32_t prefab_index, engine::Vector3<float> const* position, FooterType type,
                                                   FooterConnectionStyle style, std::uint32_t color, SupportFlag const* flags, float rotation,
                                                   float height_offset);
    SupportBeam* add_generated_beam(std::int32_t prefab_index, SupportNode* start, SupportNode* end, BeamType type, SupportFlag const* flags,
                                      std::uint32_t color, float width, float height, float roll);
    SupportBeamNode* add_ungenerated_beam_node(std::int32_t prefab_index, SupportBeam* beam, float relative_position);
    SupportBeamNode* add_generated_beam_node(std::int32_t prefab_index, SupportBeam* beam, float relative_position);
    void add_generated_beam_nodes(std::int32_t prefab_index, SupportBeam* beam, bool at_start, bool at_end, float start_distance,
                                  float end_distance, float minimum_spacing);
    void add_generated_beam_end_and_interior_nodes(std::int32_t prefab_index, SupportBeam* beam, bool at_start, bool at_end,
                                                   float start_distance, float end_distance, float minimum_spacing);
    void add_generated_cross_braces(std::int32_t prefab_index, SupportBeam* first, SupportBeam* second, std::uint8_t type, std::uint32_t color,
                                    bool dims_tunnel, float spacing, float size, float roll, float extension);
    void place_rail_connector_prefab(SupportPrefab const* prefab, engine::Matrix4x3rm<double> const* frame, CustomTrack* track,
                                     double const* step_coord, Terrain* terrain, std::uint8_t placement_value, std::uint32_t color,
                                     SupportTrackPoint* point, bool dims_tunnel);
    bool refresh_wood_magic(Terrain* terrain);
    void iterate_nodes(SupportNodeIterator& iterator, bool user_nodes, bool generated_nodes);
    OwnedSupportBeam remove_beam_at(std::int32_t index);
    void delete_beam_at(std::int32_t index);
    std::int32_t generated_object_index(void const* object) const;
    OwnedRailConnector take_attachment(std::size_t index);
    OwnedFooterNode take_generated_footer_node(std::size_t index);
    OwnedSupportBeam take_generated_beam(std::size_t index);
    OwnedFreeNode take_generated_free_node(std::size_t index);
    OwnedFreeNode take_free_node(std::int32_t index);
    OwnedFooterNode take_footer_node(std::int32_t index);
    void insert_owned_free_node(std::int32_t index, OwnedFreeNode& node);
    void insert_owned_footer_node(std::int32_t index, OwnedFooterNode& node);
    void insert_owned_beam(std::int32_t index, OwnedSupportBeam& beam);
    void remove_footer_node_at(std::int32_t index);
    void remove_free_node_at(std::int32_t index);
    void remove_marked_supports();
    void add_dependent_supports(std::vector<Support*>& supports);
    void exchange_beams(std::vector<std::unique_ptr<SupportBeam>>& other);
    void restore_original_beams(engine::JobState* job_state, SupportsBuffer& buffer);
    void update_restored_beams(engine::JobState* job_state, std::vector<std::unique_ptr<SupportBeam>>* beams);
    void update_attached_beams_cache();
    void clear_attached_beams_cache();
    engine::RefObject* generated_rail_connector_object(std::int32_t index) const;
    SupportBeam* resolve_beam(SupportHandle const& handle) const;
    std::int32_t beam_index(SupportBeam const* beam) const;
    SupportBeamNode* resolve_beam_node(SupportHandle const& handle) const;
    SupportFreeNode* resolve_free_node(SupportHandle const& handle) const;
    SupportRailNode* resolve_rail_node(SupportHandle const& handle) const;
    SupportRailConnector* resolve_rail_connector(SupportHandle const& handle) const;
    SupportRailConnector* add_rail_connector(std::int32_t prefab_index, std::int32_t kind, std::uint32_t properties, std::uint32_t color, float size,
                                               engine::Matrix4x3rm<double> const* frame, CustomTrack* track, double const* step_coord, bool dims_tunnel);
    Support* resolve_support(SupportHandle const& handle) const;
    SupportHandle to_handle(Support const* support) const;
    SupportNode* resolve_node(SupportHandle const& handle, bool clamp_rail_index) const;
    bool insert_beam(bool allow_parallel_beam, std::int32_t index, SupportHandle const* start, SupportHandle const* end, bool clamp_rail_index,
                     BeamType type, SupportFlag const* flags, float first_size, float second_size, float roll, std::uint32_t color,
                     std::string* error);
    SupportBeam* add_beam(SupportNode* start, SupportNode* end, std::int32_t type, SupportFlag const* flags, float first_size,
                            float second_size, float roll, std::uint32_t color);
    bool validate_beam_nodes(bool allow_parallel_beam, SupportHandle const& start, SupportHandle const& end, bool clamp_rail_index, std::string* error,
                             SupportNode** start_node, SupportNode** end_node) const;
    void reset_shared();
    std::int32_t add_support_beam(bool first, BeamNode const* start, BeamNode const* end, bool second, BeamType type, SupportFlag const* flags,
                                  std::uint32_t color, float first_offset, float second_offset, float third_offset);
    SupportFreeNode* add_free_support_node(engine::Vector3<float> const& position, SupportFlag const* flags);
    SupportFooterNode* add_footer_support_node(engine::Vector3<float> const* position, FooterType type, FooterConnectionStyle style, float first, float second,
                                                 std::uint32_t color, SupportFlag const* flags);
    void attach_owned_object(engine::IntrusivePointer<SupportsOwningMultiObjectPickObject> Supports::*member, SupportsOwningMultiObjectPickObject* object);
    void clear_node_caches();
    SupportTrackPoint* resolve_track_point(SupportHandle const& handle) const;
    SupportNode* corresponding_node(std::vector<std::unique_ptr<SupportBeam>> const& original, std::size_t current, SupportNode* node);
    void add_coaster_supports_changes();
    void build(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
               CoasterStyleSettings* style_settings, NLCoaster* coaster);
    SupportFreeNode* free_node_at(std::int64_t index) const;
    void mark_shared_beam_ends() const;
    void export_prefab(std::map<void const*, std::string>& identifiers, engine::XMLTagElement* supports_tag, SupportTrackPoint* point,
                       SupportRailConnector* connector, double center_rails_coord, std::int32_t custom_track_index);
    void build_roof_truss(SupportFlag const* flags, std::uint32_t color, StationLayout* layout, engine::Matrix4x3rm<float> const* frame, bool run_start,
                          bool run_end, bool crossbeam, engine::Vector3<float>* first, engine::Vector3<float>* second, engine::Vector3<float>* third,
                          engine::Vector3<float>* fourth, engine::Vector3<float>* fifth);
    void build_wall_supports(WallGraph const* graph, std::uint32_t color);
    void add_storage_ground_support(SupportFreeNode* node, engine::Matrix4x3rm<float> const* frame, std::uint64_t color, double size);
    void build_storage_arch(SupportFreeNode* first, SupportFreeNode* second, std::uint64_t color, std::vector<SupportFreeNode*>* nodes,
                            std::vector<engine::Vector3<float>>* positions, std::vector<engine::Vector3<float>>* normals, double size);
    void build_storage_frame_box(engine::Matrix4x3rm<float> const* frame, SupportFreeNode* first_lower, SupportFreeNode* second_lower,
                                 SupportFreeNode* first_upper, SupportFreeNode* second_upper, std::uint64_t color, SegmentQuadBatch* batch,
                                 float lower_y, float upper_y, float half_width, double size, bool closed);
    SupportBeam* best_continuing_beam(SupportBeam const* beam, SupportNode const* node) const;
    void continuation_joint(SupportBeam const* beam, SupportBeam const* continuation, SupportNode const* node, BeamType type, bool* cap,
                            float* bend_angle, engine::Vector3<float>* bend_axis, bool* rounded_joint) const;
    void add_track_mount_beams(NLCoaster const* coaster, Track const* track, float first, float second, float third, bool inverted);
    void add_table_beam(SupportFreeNode* start, SupportFreeNode* end, SupportFlag flags, float first_size, float second_size,
                        engine::Matrix4x3rm<float> const& frame, std::uint32_t color);
    SupportBeam* checked_beam(std::int32_t index) const;
    SupportFreeNode* add_free_node_at(engine::Vector3<float> const& position, SupportFlag flags);
    void collect_selected_nodes(std::vector<Support*>& selected);
    void collect_selected_beam_nodes(std::vector<Support*>& selected);
    static bool graph_connects(std::vector<Support*>& pending_supports, SupportBeam* from, SupportBeam const* target);
    static void order_by_dependency(std::vector<Support*>& supports);

private:
    void build_beams(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                     CoasterStyleSettings* style_settings, NLCoaster* owner);
    void build_beam_module(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                           CoasterStyleSettings* style_settings, SupportBeam* beam, FinalRenderModule* module, NLCoaster* owner);
    void build_footers(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                       CoasterStyleSettings* style_settings);
    static void build_rail_connectors(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                      NLCoaster* owner);
    static void attach_beams_to_cache(std::vector<std::unique_ptr<SupportBeam>> const& attached_beams);
    static void detach_and_clear(std::vector<std::unique_ptr<SupportBeam>>& detached_beams);
    template <typename Node>
    static void detach_and_clear(std::vector<std::unique_ptr<Node>>& nodes);
    template <typename Element>
    static Element* element_at(std::vector<std::unique_ptr<Element>> const& elements, std::int32_t index);
    template <typename Element>
    static SupportNode* node_at(std::vector<std::unique_ptr<Element>> const& elements, std::int32_t index);
    template <typename Element>
    static std::int64_t element_index(std::vector<std::unique_ptr<Element>> const& elements, void const* wanted);
    template <typename Element>
    static Element const& unsigned_checked_element(std::vector<Element> const& elements, std::uint64_t index);
    static SupportHandle indexed_handle(SupportHandleType type, std::int64_t index);
    static bool prefab_index_rejected(std::int32_t prefab_index);
    SupportBeam* beam_at(std::size_t index, std::size_t size) const;
    SupportBeam* add_roof_beam(SupportFlag const* flags, std::uint32_t color, SupportNode* start, SupportNode* end, engine::Matrix4x3rm<float> const* frame);
    template <typename Visit>
    bool for_each_support_track_point(Visit const& visit) const;
    template <typename Node>
    void remove_marked_nodes(std::vector<std::unique_ptr<Node>>& nodes);
    template <typename Support>
    static void remove_taken(std::vector<Support>& supports, std::size_t index);
    template <typename Support>
    static std::unique_ptr<Support> checked_take(std::vector<std::unique_ptr<Support>>& supports, std::size_t index);
};

float height_above_terrain_blend(engine::Vector3<float> const& position, Terrain const* terrain, float slope, float scale);

void erase_pick_object(std::vector<engine::IntrusivePointer<engine::RefObject>>& objects, engine::RefObject* pick);

inline SupportNode* added_beam_node(SupportBeam* beam, float relative_position) {
    auto const index = beam->add_beam_node(relative_position, BeamNodeType::standard_node);
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    ASSERT_VECTOR_INDEX(position, beam->beam_nodes.size());
    return beam->beam_nodes[position].get();
}

}
