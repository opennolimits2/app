#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/axis_aligned_bounding_box.hpp"
#include "engine/entity.hpp"
#include "engine/matrix.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/edit_object_group.hpp"
#include "nolimits/harness_sound.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/train_setup.hpp"
#include "engine/mutex.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/special_track_building.hpp"
#include "nolimits/spline_view_bit.hpp"
#include "nolimits/station_pair.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/train.hpp"
#include "nolimits/nl4d_parameter_point.hpp"
#include "nolimits/roll_point.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct StereoViewSetup;
}

namespace engine::nlvm {
struct VMState;
}

namespace nolimits {
struct BlockNode;
struct CoasterIntern;
struct NLCommand;
struct ComputeRestrictionsCommand;
struct Terrain;
struct TrackPoint;
struct EditObject;
struct Track;
struct CustomTrack;
struct BlockSystem;
struct MessageLog;
struct MessageLogOwner;
struct Park;
struct PathTable;
struct NLSection;
struct NLSpecialTrack;
struct Supports;
struct Support;
struct SupportFooterNode;
struct SupportRailConnector;
struct SwitchTrackForkSpecialTrack;
struct SwitchTrackMergeSpecialTrack;
struct TransferTableSpecialTrack;
struct NLTrackTrigger;
struct TrackTriggerPoint;
struct ScriptRunner;
struct CustomTrackNodes;
struct TrackSampleConsumer;
struct EditorSelectedPick;
struct SectionPosition;
struct BuildingGroup;
struct ElementTrackData;
struct CoasterCombSplineBoxGenerator;
struct CoasterSplineDataConverter;
struct RollPoint;
struct Segment;

enum class BlockMode;

enum class FrictionModelType {
    low_air_drag = 0,
    linear_drag = 1,
    per_bogie_friction = 2,
    custom = 3,
    standard_air_drag = 4,
};

enum class OperatingMode {
    standard = 0,
    maintenance_guarded = 1,
    scripted = 2,
};

enum class CoasterEventType {
    trigger_entered = 1,
    trigger_left = 2,
    automatic_block_mode = 3,
    manual_block_mode = 4,
    full_manual_block_mode = 5,
    advance_forward_requested = 6,
    advance_backward_requested = 7,
};

struct CoasterEvent {
    void const* source = nullptr;
    NLTrain const* train = nullptr;
    std::int32_t parameter = 0;
    CoasterEventType type = {};
};

struct CoasterTrackSummary;

struct FrictionModel {
    virtual ~FrictionModel() = default;

    virtual double deceleration(double velocity) const = 0;
};

struct FrictionTerms {
    double rolling_resistance = 0;
    std::optional<double> linear_term;
    double air_drag = 0;
};

FrictionTerms friction_terms(CoasterStyle const& coaster_style, FrictionModelType type, std::array<double, 2> const& custom_friction);
std::array<double, 2> custom_friction_start(FrictionTerms const& terms, FrictionModelType type, std::int32_t bogie_count);

struct Park;

struct CoasterStation {
    BlockNode* block = nullptr;
    StationStateMachine const* state_machine = nullptr;
    NLSection* section = nullptr;
};

struct NLCoaster : engine::Entity {
    struct TubeSplineColorGenerator;
    struct CombSplineGenerator;

    NLCoaster();
    ~NLCoaster() override;
    void const* query_interface(void const* identifier) const override;
    bool name(std::string* path) override;

    std::unique_ptr<MessageLogOwner> message_log_owner;
    Park* park = nullptr;
    std::shared_ptr<CoasterStyle> style;
    std::unique_ptr<Supports> supports;
    engine::Mutex update_mutex;
    std::string coaster_name;
    std::string coaster_style_name;
    std::vector<engine::IntrusivePointer<CustomTrack>> custom_tracks;
    std::vector<std::unique_ptr<NLSpecialTrack>> special_tracks;
    std::vector<Track> tracks;
    std::vector<BlockNode*> block_nodes;
    std::vector<BlockNode*> start_block_nodes;
    std::vector<std::unique_ptr<NLTrain>> trains;
    std::vector<CoasterEvent> events;
    std::unique_ptr<BlockSystem> block_system;
    std::vector<CoasterStation> stations;
    std::vector<std::string> style_option_names;
    HeartlineOffsetSource heartline_offset_source = HeartlineOffsetSource::center_of_rails;
    engine::Vector2<double> custom_heartline_offset;
    CoasterStyleSettings style_settings;
    std::uint32_t changes = 0;
    std::uint64_t update_duration = 0;
    OperatingMode operating_mode = OperatingMode::standard;
    BlockMode block_mode = {};
    FrictionModelType friction_model_type = FrictionModelType::standard_air_drag;
    double custom_friction_constant = 0.03;
    double custom_friction_quadratic = 0.0001;
    double four_dimensional_center = 0;
    double default_four_dimensional_parameter = 0;
    HarnessSound harness_sound = HarnessSound::style;
    bool mute_trains_roll = false;
    engine::AxisAlignedBoundingBox bounds;
    TrainSetup coaster_train_setup;
    ScriptCollection script_collection;
    std::vector<engine::IntrusivePointer<engine::nlvm::VMState>> script_states;
    ScriptRunner* script_runner = nullptr;
    std::unique_ptr<EditObject> first_edit_object;
    std::unique_ptr<EditObject> second_edit_object;
    std::unique_ptr<CoasterIntern> intern;
    std::unique_ptr<FrictionModel> friction_model;
    std::size_t processed_event_count = 0;
    bool step_point_pos_and_length_update_only = false;
    bool rebuilds_flagged_tracks_only = false;
    bool frozen = false;
    bool freeze_after_load = false;
    bool built = false;
    bool intern_refresh_pending = false;
    bool running = false;
    bool paused = false;
    bool emergency_stop = false;
    bool hide_wireframe = false;
    bool block_reset_pending = false;
    bool track_speeds_computed = false;
    bool refined_track_speeds_computed = false;
    bool tracks_changes = true;
    bool saved_tracks_changes = false;
    bool scripts_restart_requested = false;

    std::string& name() {
        return coaster_name;
    }

    std::string const& name() const {
        return coaster_name;
    }

    std::string& style_name() {
        return coaster_style_name;
    }

    std::string const& style_name() const {
        return coaster_style_name;
    }

    TrainSetup& train_setup() {
        return coaster_train_setup;
    }

    TrainSetup const& train_setup() const {
        return coaster_train_setup;
    }

    bool move_position(double distance, NLTrackPos& position, TrackTrace trace_index, bool clear_ranges, TrackRanges* ranges) const;
    bool track_ranges_between(NLTrackPos const& from, NLTrackPos const& to, bool clear_ranges, TrackRanges& ranges) const;
    bool update_train_ranges(NLTrain& train) const;
    bool place_cars(NLTrain const& train, bool placement_only) const;
    void update_car_frames(NLTrain const& train) const;
    void update_train_rendered_objects() const;
    void rebuild_trains(bool clear_existing, bool recreate);
    bool nearest_track_point(bool cooperative, bool lock_flagged_tracks, engine::Vector3<float> const* position, float maximum_distance, bool limit_distance,
                             bool coarse_sampling, float* nearest_distance, NLTrackPos* nearest);
    void update_friction_model();
    void remove_custom_track(std::int32_t index);
    void rebuild_tracks();
    void discard_processed_events();
    void push_event(CoasterEvent const& event);
    void request_advance_forward(std::int32_t station_index);
    void request_advance_backward(std::int32_t station_index);
    void process_trigger(NLTrackTrigger& trigger, NLTrain& train, NLTrackPos const& position, bool silent);
    void set_block_mode(BlockMode mode);
    Track const& track_at(std::uint32_t index) const;
    void clamp_position_to_tracks(NLTrackPos& position) const;
    std::int32_t find_track_index(Track const* track) const;
    std::int32_t index_of_base_track(BaseTrack const* base_track) const;
    std::int32_t next_track_index(std::int32_t index) const;
    std::int32_t previous_track_index(std::int32_t index) const;
    std::int32_t custom_track_index(CustomTrack const* custom_track) const;
    std::int32_t special_track_index(NLSpecialTrack const* special_track) const;
    std::int32_t branch_track_index(NLSpecialTrack const* special_track, std::int32_t branch) const;
    CustomTrack* custom_track_at(std::int32_t index) const;
    NLSpecialTrack* special_track_at_index(std::int32_t index) const;
    void add_changes(std::uint32_t const& flags);
    bool rebuild(NLCommand* command);
    bool compute_restrictions(std::int32_t track_index, ComputeRestrictionsCommand* command);
    void register_track_sections();
    void compute_track_speeds();
    void compute_refined_track_speeds();
    void add_track_tube_edit_object(EditObject* edit_object, Track* track, TubeSplineColorGenerator* visitor, std::int32_t point_count,
                                    double spacing, float radius);
    void measure_track_extremes(CoasterTrackSummary* summary);
    void refresh_intern();
    void rebuild_block_system();
    void rebuild_stations();
    bool assign_trains_to_blocks(MessageLog* log);
    bool validate_train_placement(MessageLog* log);
    bool validate_unique_names();
    void freeze(engine::JobState& job);
    void finish_freeze(engine::JobState& job);
    void unfreeze(engine::JobState& job);
    void unbuild();
    void build_track_edit_objects(bool is_editor_coaster);
    void build_train_edit_objects();
    void update_edit_objects(EditObjectGroup* objects, void const* hovered_pick_object, std::int64_t marker, SplineViewBit const* view_mask,
                             std::uint64_t selected_value, bool is_editor_coaster);
    void build_edit_handles(EditObjectGroup* objects, void const* hovered_pick_object, std::int64_t marker, SplineViewBit const* view_mask,
                            std::uint64_t selected_value);
    NLTrain const* train_pointer_at(std::uint32_t index) const;
    void add_error(char const* message) const;
    void add_warning(char const* message) const;
    bool supports_manual_block_mode() const;
    bool can_release_emergency_stop(char const** reason) const;
    bool can_set_block_mode(std::string* reason, bool semi_manual, bool allow_current_mode) const;
    bool can_set_full_manual_mode(std::string* reason, bool allow_current_mode) const;
    void set_emergency_stop(bool active);
    std::int32_t station_index(StationStateMachine const* machine) const;
    void notify_switch_changed(bool resets_blocks);
    void handle_crash();
    bool find_sound_environment(std::int32_t zone, engine::Vector3<float> const* position, std::int32_t* index, float* strength);
    void update(float time_step);
    engine::Vector2<double> heartline_offset(CoasterStyle const* coaster_style) const;
    static engine::Vector2<double> heartline_offset(CoasterStyle const* coaster_style, HeartlineOffsetSource source, engine::Vector2<double> const& custom_offset);
    std::int32_t nearest_train_index(engine::Vector3<float> const& point, float maximum_distance) const;
    void update_scene_objects(engine::StereoViewSetup const* camera) const;
    bool frame_at(NLTrackPos const& position, bool reversed, engine::Matrix4x3rm<double>& frame, double* four_dimensional_parameter,
                  float* sky_light_factor) const;
    bool look_ahead_point(std::int32_t train_index, std::int32_t car_index, float distance, engine::Vector3<float>& point) const;
    bool view_point_matrix(std::int32_t train_index, std::int32_t car_index, std::int32_t seat_index, engine::Matrix4x3rm<float>* matrix,
                           engine::Matrix4x3rm<float>* view_frame, engine::Vector3<float>* view_position) const;
    void process_track_changes();
    void collect_tracks(std::vector<Track>& tracks);
    void finish();
    void add_custom_track(std::int32_t index);
    bool add_special_track(SpecialTrackType type);
    std::unique_ptr<NLSpecialTrack> remove_special_track(std::int32_t index);
    void insert_special_track(std::int32_t index, std::unique_ptr<NLSpecialTrack>& special_track);
    void clear_editor_selection();
    void reset_for_edit();
    CustomTrack* selected_standard_track_end_vertex() const;
    NLVertex* selected_vertex(bool* several) const;
    void set_name(std::string const& name);
    void set_style_name(std::string const& style);
    void set_style_settings(CoasterStyleSettings const& settings);
    void set_hide_wireframe(bool hidden);
    void set_operating_mode(OperatingMode mode);
    void set_heartline_offset_source(HeartlineOffsetSource source);
    void set_custom_heartline_offset(std::array<double, 2> const& offset);
    void set_friction_model_type(FrictionModelType type);
    void set_custom_friction(double constant, double quadratic);
    void get_custom_friction(double& constant, double& quadratic) const;
    void set_scripts(ScriptCollection const& scripts);
    void set_train_setup(TrainSetup const& setup, bool unidentified);
    void apply_style(engine::JobState& job, NLCommand* preceding, CoasterStyleId style_id);
    bool start(engine::JobState* job, ScriptRunner* runner);
    void measure_track_summary(CoasterTrackSummary* summary);
    NLSection* selected_segment_section() const;
    bool section_selected(NLSection const* section) const;
    bool segment_pick_selected(PickObject const* pick, std::int64_t index) const;
    Segment* selected_segment(bool* several) const;
    TrackTriggerPoint* selected_track_trigger_point(bool* several) const;
    NL4DParameterPoint* selected_four_dimensional_parameter_point(bool* several) const;
    NLSpecialTrack* selected_special_track(bool* several) const;
    RollPoint* selected_roll_point(bool* several) const;
    bool selected_vertex_range(std::int32_t* track_index, std::int32_t* first_selected_vertex, std::int32_t* last_selected_vertex) const;
    EditorSelectedPick selected_pick_object() const;
    std::int32_t index_of_custom_track(void const* track) const;
    void finish_scene_update();
    void restart_scripts(engine::JobState* job, void* runner);
    void collect_other_section_names(NLSection const* excluded, std::vector<std::string>* names) const;
    SectionPosition find_section_position(NLSection const* section) const;
    void refresh_support_option_flags();
    std::string unnamed_section_name();
    void collect_options(OptionNames* options) const;
    std::unique_ptr<BlockNode> create_section_block_node(NLSection* section, CustomTrack* custom_track, bool scripted);
    void connect_next_connections(BlockNode& node, NLSpecialTrack& special_track, std::vector<CustomTrackNodes> const& pairs);
    void connect_previous_connections(BlockNode& node, NLSpecialTrack& special_track, std::vector<CustomTrackNodes> const& pairs);
    bool trains_do_not_overlap(MessageLog* log);
    bool train_placed(NLTrain& train, MessageLog* log);
    std::string unnamed_special_track_name();
    void add_track_comb_handles(EditObject* edit_object, SplineViewBit const* view_mask);
    std::int32_t friction_bogie_count(CoasterStyle const& coaster_style) const;
    bool track_selected(CustomTrack const& track) const;
    void queue_compute_restrictions(NLCommand* command, engine::JobState& job_state, std::int32_t track_index);
    void assign_track_owners(TrackSegmentation const& segmentation, Track const* track);
    void create_coaster_scripts(engine::JobState* job, ScriptRunner* runner);
    bool move_train(NLTrain& train, double distance) const;
    Track const& checked_track(std::uint64_t index) const;
    void visit_track_samples(double step_fraction, Track const* track, NLCoaster::CombSplineGenerator* producer, TrackSampleConsumer* consumer) const;
    void add_supports_changes();
    void apply_switch_motion(std::int32_t special_track_index, SwitchMotion motion) const;
    void add_tube(EditObject* edit_object, Track* track);
    CoasterCombSplineBoxGenerator comb_box_generator(EditObject* edit_object, CoasterSplineDataConverter* converter, float scale_x, float scale_y,
                                                       bool mirrored);
    void add_radius_comb(EditObject* edit_object, Track* track, std::uint32_t layers, bool mirrored);
    void add_g_force_comb(EditObject* edit_object, Track* track);
    void add_time_comb(EditObject* edit_object, Track* track);
    void add_speed_comb(EditObject* edit_object, Track* track);
    void add_blocks_tube(EditObject* edit_object, Track* track);
    void collect_building_storage_sections(std::vector<StationPair>* pairs) const;
    void collect_building_groups(std::vector<BuildingGroup>* groups) const;
    void collect_track_attachment_records(std::vector<TrackAttachmentRecord>& records) const;
    bool selected_connection_vertices(std::int32_t* start_track_index, NLSpecialTrack** start_special_track, std::int32_t* start_index,
                                      std::int32_t* end_track_index, NLSpecialTrack** end_special_track, std::int32_t* end_index) const;
    bool selected_vertex_series(std::int32_t* track_index, std::int32_t* first_vertex, std::int32_t* last_vertex) const;
    double optimize_roll_point_angle(Track const* track, CustomTrack const* custom_track, RollPoint* roll_point, double step, double minimum,
                                     double maximum, double* angle_out, bool* vertical_out, double* acceleration_out);
    void recenter_element_data(ElementTrackData& data) const;
    BlockNode* block_node(std::uint32_t section) const;
    BlockNode* scripted_block_node(std::uint32_t section) const;
    std::int32_t special_track_index_with_name(std::string const& name) const;
    NLSpecialTrack* special_track_in(std::int32_t index) const;
    bool manual_switching_possible() const;
    bool has_track(std::int32_t index) const;
    NLTrain* train_in(std::int32_t index) const;
    bool has_trains() const;
    void collect_connected_track_indices(std::int32_t start_index, std::vector<std::int32_t>* connected) const;
    BaseTrack* find_next_track_group(Track const* current, bool forward) const;
    bool station_switch_of_train(NLTrain const* train) const;
    char const* full_manual_blocker() const;
    void collect_selected_rail_connectors(std::vector<Support*>& selected) const;
    void insert_point(CustomTrack* track, TrackPoint* point, std::int32_t& inserted_index);
    Segment* last_segment_of_previous_track(Track const* track) const;
    Segment* first_segment_of_next_track(Track const* track) const;

private:
    static void sort_block_entries(std::vector<BlockOrderEntry>& entries);
    static void store_ordered_nodes(std::vector<BlockNode*>& target, std::vector<BlockOrderEntry> const& entries);
    static void set_several(bool* several, bool value);
    template <typename Point, Point* (TrackPoint::*as_point)()>
    Point* selected_track_point(bool* several) const;
    static bool contains_track_index(std::vector<std::int32_t> const& indices, std::int32_t index);
};

bool sections_are_parallel(NLSection const* first, NLSection const* second, double length_tolerance, double maximum_distance, double minimum_distance,
                           double angle_tolerance, double height_tolerance);
NLSection* find_parallel_station(NLSection* section, std::vector<NLSection*> const* stations, bool* is_first, std::int32_t* segment_count);
void place_special_track_building(engine::JobState* job_state, CoasterIntern* intern, PathTable* table, NLCoaster* coaster,
                                  engine::Matrix4x3rm<float> const* frame, SpecialTrackBuilding const* building);
struct RailConnectorPlacement;
struct SupportNodeMainBeam;
void build_support_footer(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                          CoasterStyleSettings* style_settings, SupportFooterNode* footer);
void build_support_rail_connector(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                  SupportRailConnector* connector, bool applied, NLCoaster* coaster, float value);

void set_block_node_mode(BlockNode& node, BlockMode mode);
void apply_full_manual_section_limits(NLSection& section);

}
