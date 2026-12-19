#pragma once

#include "engine/file_path.hpp"
#include "engine/scalar_math.hpp"
#include "engine/shared_resource.hpp"
#include "engine/vector.hpp"
#include "nolimits/brake_slot_build_info.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/cross_tie_flag.hpp"
#include "nolimits/model_placement_parameters.hpp"
#include "nolimits/rail_connector_placement_type.hpp"
#include "nolimits/special_track_parameters.hpp"
#include "nolimits/track_style_id.hpp"
#include "nolimits/transport_slot_build_info.hpp"
#include "nolimits/version_number.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct Texture;
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
struct NLSection;
struct Segment;
struct SegmentPlacementLayout;
struct TrackAttachmentRecord;
struct VersionNumber;
struct SectionOrSegment;
struct BrakeSlotBuildInfo;
struct TransportSlotBuildInfo;
struct SceneObjectCache;
struct TrackMeshContext;
struct ModelPlacementParameters;
struct EditObjectMatrixStack;
struct SlotRequest;
struct PathTable;
struct TrackSegmentBuildContext;
struct CoasterStyleSettings;
struct SegmentDeviceExtents;
struct NLCoaster;
enum class DeviceSlot;

struct TrackAttachmentMatch;

struct CenterOffsetRequest {
    Segment const* segment = nullptr;
    double segment_length = 0;
    double distance_into_segment = 0;
    std::int32_t connector_kind = 0;
    std::int32_t current_slot = 0;
    std::int32_t previous_slot = -1;
    std::int32_t next_slot = -1;
};

constexpr double DEFAULT_SPINE_TYPE_SCALE = 0.4064;

struct TrackStyleSpineType {
    engine::FilePath name;
    RailConnectorPlacementType kind = RailConnectorPlacementType::single_node;
    double scale = DEFAULT_SPINE_TYPE_SCALE;
    float weight = 1.0f;
    VersionNumber minimum_version;
    bool weight_scales_with_segment = true;
    bool allows_support_cross_ties = true;
    bool enabled = false;

    void reset();
};

struct RascTieIntersectionLength {
    RailConnectorPlacementType identifier = RailConnectorPlacementType::none;
    double tie_length = 0;
    double brake_and_transport_length = 0;
    double catwalk_length = 0;
};

constexpr std::size_t TRACK_STYLE_SPINE_TYPE_COUNT = 8;
constexpr std::size_t TRACK_STYLE_RASC_TIE_INTERSECTION_LENGTH_CAPACITY = 10;

struct TrackStyleCore {
    engine::FilePath data_folder;
    engine::FilePath no_paint_name;
    double track_width = 0;
    double cross_tie_open_end_margin = 0;
    double spine_open_end_margin = 0;
    std::array<double, TRACK_STYLE_SPINE_TYPE_COUNT> piece_spacings = {};
    double cross_tie_run_step = 0;
    bool inverted = false;
    bool wooden_track = false;
    bool new_specular = false;
    bool no_paint_metal = false;
    LiftMotorSoundType chain_lift_motor_sound_type = LiftMotorSoundType::none;
    LiftMotorSoundType tire_lift_motor_sound_type = LiftMotorSoundType::none;
    std::uint8_t visible_color_fields = 0;
    std::array<TrackStyleSpineType, TRACK_STYLE_SPINE_TYPE_COUNT> spine_types;
    std::array<engine::FilePath, TRACK_STYLE_SPINE_TYPE_COUNT> spine_color_scheme_names;
    std::int32_t rasc_tie_intersection_length_count = 0;
    std::array<RascTieIntersectionLength, TRACK_STYLE_RASC_TIE_INTERSECTION_LENGTH_CAPACITY> rasc_tie_intersection_lengths;

    TrackStyleCore();
    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
    void reset_spine_types();
    TrackStyleSpineType const* enabled_spine_type(std::uint32_t index) const;
    char const* spine_color_scheme_name(std::uint32_t index) const;
    void reset_object_paths();
    void set_spine_color_scheme(std::uint32_t index, char const* name);
    TrackStyleSpineType* set_spine_type(std::uint32_t index, char const* name);
    void set_rasc_tie_intersection_length(RailConnectorPlacementType identifier, double tie_length, double brake_and_transport_length, double catwalk_length);
    engine::Vector3<double> rasc_tie_intersection_length(RailConnectorPlacementType identifier) const;
};

enum class AntirollBackSound {
    none,
    wooden_chain,
    bobsled,
    corkscrew,
    hybrid,
};

struct ChainParameters {
    double chain_x = 0.12;
    double chain_y = 0;
    double chain_width = 0.15;
    double chain_relative_cover_width = 0.4;
    double antiroll_x = -0.12;
    double antiroll_y = 0;
    double antiroll_width = 0.1;
    double antiroll_height = 0.1;
    double gear_diameter = 0.6;
    double base_plate_width = 0.1;
    double base_plate_height = 0.01;
    double base_plate_x = 0;
    double base_plate_y = 0;
    bool inverted = false;
    bool double_antiroll = false;
    bool cover_antiroll = false;
    bool antiroll_skip_left_when_tire = false;
    bool antiroll_skip_right_when_tire = false;
    bool has_base_plate = false;
    AntirollBackSound antiroll_back_sound = AntirollBackSound::none;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
};

struct TrackStyle {
    virtual engine::Vector2<float> const* rail_position(std::uint32_t index, std::int32_t slot) const = 0;
    virtual engine::Vector3<double> center_offset_at(CenterOffsetRequest const& request) const;
    virtual engine::Vector3<double> center_offset(Segment const* segment, std::int32_t slot) const = 0;
    virtual void build_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                                      double piece_length, double piece_start, double piece_end, double accumulated_length) const = 0;
    virtual void add_slot_edit_objects(EditObjectMatrixStack* stack, std::int32_t slot) const;
    virtual void build_tie_step(TrackMeshContext const* context) const;
    virtual void build_transformed(TrackMeshContext const* context) const;
    virtual std::int32_t step_count_override(std::int32_t kind, std::uint32_t first, std::uint32_t second, TrackAttachmentMatch const* second_source,
                                             TrackAttachmentMatch const* first_source, double distance, double length) const;
    virtual std::int32_t plain_track_slot(Segment const* segment, std::int32_t requested) const;
    virtual void copy_mode_value(CoasterStyleSettings* settings, Segment const* segment, bool exact_modes_only) const;
    virtual std::shared_ptr<engine::Texture> pattern_texture(CoasterStyleSettings const* settings, std::int32_t enabled) const;
    virtual std::int32_t has_feature(std::int32_t kind, Segment const* segment) const;
    virtual void build_first_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const;
    virtual void build_second_brake_slot(engine::JobState* job_state, BrakeSlotBuildInfo* info, SlotRequest const* request) const;
    virtual void build_first_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const;
    virtual void build_second_transport_slot(engine::JobState* job_state, TransportSlotBuildInfo* info, SlotRequest const* request) const;
    virtual ~TrackStyle();

    TrackStyleId style_id = TrackStyleId::schwarzkopf_classic;
    TrackStyleCore core;
    ChainParameters chain;
    SpecialTrackParameters special_tracks;
    std::unique_ptr<SceneObjectCache> scene_object_cache;
    std::shared_ptr<CoasterAndTrackStyleConsts> coaster_and_track_style_consts;

    TrackStyle(TrackStyleId style_id, double track_width);
    void load_style_file(engine::FilePath const& path);
    std::int32_t mapped_slot(Segment const* segment) const;
    double piece_spacing(std::int32_t slot) const;
    std::int32_t piece_count(std::int32_t slot, double length) const;
    std::int32_t recount_pieces(engine::JobState* job_state, std::int32_t piece_count, Segment const* segment, NLCoaster const* coaster,
                                std::vector<TrackAttachmentRecord> const* attachment_records, double range_start, double range_length,
                                double track_length);
    RailConnectorPlacementType spine_kind_and_scale(Segment const* segment, double* scale) const;
    bool allows_support_cross_ties(Segment const* segment) const;
    float spine_weight(Segment const* segment) const;
    void place_model(TrackMeshContext const* context, engine::FilePath const* path, ModelPlacementParameters const* parameters) const;
    void add_rail_lines(EditObjectMatrixStack* stack, std::int32_t slot, bool closed) const;
    void apply_brake_consts(BrakeSlotBuildInfo* info, char const* style_name, char const* type_name) const;
    void apply_transport_consts(TransportSlotBuildInfo* info, char const* style_name, char const* type_name) const;
    void convert_segment_style(std::int32_t* type, VersionNumber version) const;
    void transport_name(TransportType variant, NLSection const* section, std::string* name);
    void transport_names(NLSection const* section, std::string* first, std::string* second);
    void brake_name(BrakeType variant, NLSection const* section, std::string* name);
    void brake_names(NLSection const* section, std::string* first, std::string* second);
    void build_segment_placement_layout(engine::JobState* job_state, Segment const* segment, bool closed_circuit,
                                        std::vector<TrackAttachmentRecord> const* attachment_records, SegmentPlacementLayout* layout, double range_start,
                                        double range_length, double track_length);
    void compute_segment_placements(Segment const* segment, bool closed_circuit, std::vector<double>* brake_positions,
                                    std::vector<double>* transport_positions, SegmentDeviceExtents const* extents,
                                    std::vector<TrackAttachmentRecord> const* attachment_records, bool* placed_per_car, double range_start,
                                    double range_length, double track_length);
    void place_best_or_good(TrackMeshContext const* context, char const* best, char const* good, ModelPlacementParameters const& parameters) const;
    void place_by_level(TrackMeshContext const* context, char const* best, char const* good, char const* normal) const;
    void place_start_tie(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const;
    void place_model_with_bolts(TrackMeshContext const* context, char const* path_text, bool places_bolts) const;
    void place_with_bolts(TrackMeshContext const* context, char const* text, bool bolts) const;
    void place_start_model(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const;
    void place_diagonal_c_model(TrackMeshContext const* context, ModelPlacementParameters const& parameters) const;
    void place_diagonal_b_model(TrackMeshContext const* context) const;
    void place_x_car_start_tie(TrackMeshContext const* context, char const* best, char const* good, ModelPlacementParameters const& parameters) const;
    void place_tie(TrackMeshContext const* context, char const* path_text) const;
    void place_chain_lift_mount(TrackMeshContext const* context) const;
    void place_rmc_ties(TrackMeshContext const* context) const;
    void place_default_model(TrackMeshContext const* context, char const* path_text) const;
    void place_path(TrackMeshContext const* context, char const* path_text, ModelPlacementParameters const& parameters) const;
    void place_tie_model(TrackMeshContext const* context) const;
    void build_mack_segment_meshes(float tube_offset, float tube_radius, float spine_offset, engine::JobState* job_state, PathTable* table,
                                   Segment const* segment, TrackSegmentBuildContext* context, double piece_length, double piece_start,
                                   double piece_end) const;
    void place_level_model(TrackMeshContext const* context, char const* best, char const* good, char const* normal,
                           ModelPlacementParameters const& parameters) const;
    template <typename SegmentLength, typename CenterTubeSource>
    void build_tube_segment_meshes(engine::JobState* job_state, PathTable* table, Segment const* segment, TrackSegmentBuildContext* context,
                                   double piece_length, double piece_start, double piece_end, float radius, CenterTubeSource center_tube,
                                   CrossTieFlag cross_tie_flags, SegmentLength segment_length, engine::BaseObject* cross_tie_options = nullptr) const;
    engine::Vector3<double> signed_center_offset(double offset, double inverted_offset) const;
    void place_wooden_model(TrackMeshContext const* context, char const* path_text, ModelPlacementParameters const& parameters) const;
    void place_zierer_tie_model(TrackMeshContext const* context, bool places_bolts, char const* best_path, char const* normal_path) const;
    static std::shared_ptr<TrackStyle> find(TrackStyleId style_id, bool fall_back_to_default);

private:
    static std::shared_ptr<TrackStyle> create(TrackStyleId style_id);
    static bool is_supported_device_slot(DeviceSlot slot);
};

std::shared_ptr<engine::Texture> const& default_pattern_texture();

inline void TrackStyle::place_path(TrackMeshContext const* context, char const* path_text,
                                     ModelPlacementParameters const& parameters) const {
    engine::FilePath const path(path_text);
    place_model(context, &path, &parameters);
}

inline void TrackStyle::place_default_model(TrackMeshContext const* context, char const* path_text) const {
    engine::FilePath const path(path_text);
    ModelPlacementParameters const parameters;
    place_model(context, &path, &parameters);
}
}
