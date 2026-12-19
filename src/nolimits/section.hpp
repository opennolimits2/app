#pragma once

#include "engine/color.hpp"
#include "engine/unique_id.hpp"
#include "engine/flags.hpp"
#include "engine/vector.hpp"
#include "nolimits/step_coord.hpp"
#include "nolimits/track_position.hpp"
#include "nolimits/track_range.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/units.hpp"
#include "nolimits/wooden_support_options.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine {
struct JobState;
}

namespace nolimits {
enum class SegmentMeshOption;
struct CoasterStyleSettings;
struct AntiRollbackDevice;
struct BrakeDevice;
struct ChainDevice;
struct NLCoaster;
struct CoasterStyle;
struct CoasterStyleSettings;
struct NLSection;
struct LiftDevice;
struct StationGatesDevice;
struct StationPlatformDevice;
struct StationSeatLockerDevice;
struct NLTrain;
struct TransportDevice;

enum class TunnelSurroundings;

struct SectionRange {
    double trace_length = 0;
    double length = 0;
    double start = 0;
    double end = 0;
};

struct SectionOrSegment {
    NLCoaster const* coaster = nullptr;
    TrackRange range;

    virtual ~SectionOrSegment();
    Track const* track() const;
    double advance_from_start(TrackTrace trace_index, bool from_given_start, double distance, double given_start) const;
    double start_distance(TrackTrace trace_index) const;
    double end_distance(TrackTrace trace_index) const;
    double length(TrackTrace trace_index) const;
    double distance_from_start(TrackTrace trace_index, double distance) const;
    void sample_positions(std::size_t count, engine::Vector3<float>* positions) const;
    void clear();
    SectionRange section_range() const;
    double station_distance(SectionRange const& range, std::int32_t segment, std::int32_t segment_count, double offset) const;
    void station_track_frame(bool leveled, double distance, engine::Matrix4x3rm<float>& frame) const;
};

enum class TunnelType {
    none = 0,
    steel = 1,
    wooden = 2,
    round_concrete = 3,
    rectangular_concrete = 4,
    virtual_tunnel = 5,
    virtual_tunnel_without_sound = 6,
};

enum class WoodenSupportFlag {
    individual = 1u << 0,
    left_wide_supports = 1u << 1,
    right_wide_supports = 1u << 2,
    left_catwalks = 1u << 3,
    right_catwalks = 1u << 4,
    left_handrails = 1u << 5,
    right_handrails = 1u << 6,
    collision_detection = 1u << 7,
    enable_supports = 1u << 8,
    bent_spacing_six_and_a_quarter_feet = 1u << 9,
    bent_spacing_four_and_a_half_feet = 1u << 10,
    bent_spacing = bent_spacing_six_and_a_quarter_feet | bent_spacing_four_and_a_half_feet,
};

}

template <>
inline constexpr bool is_flag_enum<nolimits::WoodenSupportFlag> = true;

namespace nolimits {

inline WoodenBentSpacing wooden_bent_spacing(WoodenSupportFlag flags) {
    return static_cast<WoodenBentSpacing>(static_cast<std::uint32_t>(flags & WoodenSupportFlag::bent_spacing) >> 9);
}

struct SegmentSettings {
    std::uint32_t rail_color = 0xffffffff;
    std::uint32_t main_color = 0xffffffff;
    std::uint32_t tie_color = 0xffffffff;
    std::uint32_t handrails_color = 0xffbaacac;
    std::uint32_t catwalk_color = 0xffbaacac;
    std::array<std::uint32_t, 2> rail_lights_colors = {0xffffffff, 0xffffffff};
    std::int32_t style_slot = 0;
    std::int32_t spine_color_scheme = 0;
    WoodenSupportFlag wooden_support_flags{};
    std::uint8_t tie_spacing = 0;
    TunnelType tunnel = TunnelType::none;
    bool hidden = false;
    bool overrides_rail_color = false;
    bool overrides_tie_color = false;
    bool overrides_main_color = false;
    bool overrides_handrails_color = false;
    bool overrides_catwalk_color = false;
    bool overrides_spine_color_scheme = false;
    bool left_catwalk = false;
    bool right_catwalk = false;
    bool transparent_catwalks = false;
    bool left_rail_lights = false;
    bool right_rail_lights = false;

    bool has_tunnel() const;
    void apply_overrides(CoasterStyleSettings* target) const;
    SegmentMeshOption right_catwalk_options() const;
    SegmentMeshOption mesh_options() const;
};

struct Segment : SectionOrSegment {
    NLSection const* section = nullptr;
    SegmentSettings settings;
    std::int64_t pick_index = -1;
    bool selected = false;

    Segment();
    void assign_owner(NLCoaster const* owner, Track const* track);
    std::int32_t style_slot() const;
    double tie_spacing_factor() const;
    std::int32_t infinity_mapped_slot() const;
    bool has_special_track() const;
    TunnelType effective_tunnel_state(TunnelSurroundings surroundings) const;
};

struct TrainOnSection {
    NLTrain* train = nullptr;
    double overlap_length = 0;
    double front_distance = 0;
    double center_distance = 0;
    double rear_distance = 0;
};

enum class SectionType {
    track,
    station,
    lift,
    transport,
    brake,
    storage,
};

enum class BrakeMode {
    block,
    trim,
};

enum class BrakeType {
    friction = 0,
    magnetic = 1,
    hidden = 2,
};

enum class TransportType {
    friction_tire = 0,
    linear_motor = 1,
    hidden = 2,
};

enum class LiftType {
    chain,
    friction_tire,
    without_drive,
};

enum class BrakeCommand {
    open,
    closed,
    trim_behind_position,
    trim,
};

enum class TransportCommand {
    off,
    run,
    run_while_brake_open,
    run_with_train,
};

enum class LiftMotorType {
    motor_at_start = 0,
    motor_at_end = 1,
    silent_motor = 2,
};

enum class LiftMotorSoundType {
    none,
    standard,
    thriller_and_olympia,
};

enum class StationBuildingOption {
    full_building = 0,
    no_roof = 1,
    with_gates = 2,
    with_special_platform = 3,
    hide_all = 4,
};

enum class StationStairs {
    none = 0,
    begin_front = 1,
    begin_side = 2,
    end_front = 3,
    end_side = 4,
};

enum class StationControlPanelOption {
    automatic = 0,
    off = 1,
    at_scene_object_location = 2,
};

enum class LiftCommand {
    none,
    forward,
    creep_forward,
    backward,
    coupled,
    stop_and_go,
    run_with_train,
};

enum class LiftPhase {
    start,
    approach,
    stopping,
    waiting,
    leaving,
};


struct SectionSettings {
    std::string section_name;
    SectionType type = SectionType::track;
    BrakeMode brake_mode = BrakeMode::block;
    std::uint8_t trigger_train_position = 0;
    StationBuildingOption station_display = StationBuildingOption::full_building;
    StationStairs entrance_stairs = StationStairs::end_side;
    StationStairs exit_stairs = StationStairs::end_side;
    StationControlPanelOption control_panel = StationControlPanelOption::automatic;
    std::uint8_t storage_building = 0;
    std::array<engine::PackedColor, 3> station_colors = {{{.channels = 0xff101036}, {.channels = 0xffbaacac}, {.channels = 0xffbaacac}}};
    std::array<engine::PackedColor, 3> storage_colors = {{{.channels = 0xffa0a0a0}, {.channels = 0xff7f7f7f}, {.channels = 0xff400080}}};
    bool transport_enabled = false;
    bool complete_stop = false;
    bool brake_opened_by_transport = false;
    bool gates_disabled = false;
    bool shuttle_backwards_start = false;
    bool right_entrance = false;
    bool shuttle_speeding_down = false;
    bool anti_rollback = true;
    bool shuttle_gentle_second_pass = false;
    bool lift_stop_and_go = false;
    bool silent_lift = false;
    bool lift_runs_with_train = false;
    std::int32_t pass_through_count = 0;
    std::uint32_t shuttle_speeding_up_passes = 0;
    BrakeType brake_type = BrakeType::friction;
    TransportType transport_type = TransportType::friction_tire;
    LiftType lift_type = LiftType::chain;
    LiftMotorType lift_motor_type = LiftMotorType::motor_at_start;
    double transport_speed = 2.2222222222222223;
    double transport_acceleration = units::acceleration(0.5);
    double transport_deceleration = units::acceleration(0.3);
    double launch_speed = 27.77777777777778;
    double launch_acceleration = units::acceleration(0.8);
    double shuttle_speeding_down_minimum_speed = 0;
    double brake_deceleration = units::acceleration(0.8);
    double trim_speed = 10.0;
    double trim_speed_tolerance = 1.3888888888888888;
    double trigger_section_position = 0;
    double wait_time = 0;
    double lift_speed = 2.2222222222222223;
    double lift_acceleration = units::acceleration(0.5);
    double lift_deceleration = units::acceleration(0.1);
    double dispatch_time_mean = 50.0;
    double minimum_dispatch_time = 40.0;
    double maximum_dispatch_time = 60.0;
    double dispatch_time_deviation = 5.0;
    double extra_block_length = 0;
    std::vector<std::uint32_t> synchronized_stations;
    std::string panel_object_name;
    std::uint32_t station_id = 0;

    std::string& name() {
        return section_name;
    }

    std::string const& name() const {
        return section_name;
    }

    std::string& control_panel_object_name() {
        return panel_object_name;
    }

    std::string const& control_panel_object_name() const {
        return panel_object_name;
    }

    SectionSettings();
    char const* type_name() const;
    void apply_type_defaults(SectionType new_type);
};

struct NLSection : SectionOrSegment {
    std::unique_ptr<BrakeDevice> brake;
    std::unique_ptr<LiftDevice> lift;
    std::shared_ptr<TransportDevice> transport;
    std::shared_ptr<ChainDevice> chain;
    std::unique_ptr<AntiRollbackDevice> anti_rollback;
    std::unique_ptr<StationPlatformDevice> platform;
    std::unique_ptr<StationSeatLockerDevice> seat_locker;
    std::unique_ptr<StationGatesDevice> gates;
    SectionSettings settings;
    TrackRanges distance_ranges;
    TrainOnSection* most_overlapping_train = nullptr;
    double length = 0;
    LiftDevice* coupled_lift = nullptr;
    double transport_speed = 0;
    double transport_acceleration = 0;
    double transport_deceleration = 0;
    double fixed_speed = 0;
    double trigger_distance = 0;
    double lift_slowdown_position = 0;
    double brake_position = 0;
    float lift_waiting_time = 0;
    BrakeCommand brake_command = BrakeCommand::closed;
    TransportCommand transport_command = TransportCommand::off;
    LiftCommand lift_command = LiftCommand::none;
    LiftPhase lift_phase = LiftPhase::start;
    bool devices_prepared = false;
    bool fixed_speed_active = false;
    bool brake_position_at_center = false;
    bool type_changeable = false;
    bool devices_enabled = false;
    std::uint8_t train_count = 0;
    std::array<TrainOnSection, 32> trains;
    engine::UniqueId station_id;

    TrainOnSection const* train_entry(NLTrain const* train) const;
    bool contains_train(NLTrain const* train) const;
    double signed_distance_to(TrackTrace trace_index, NLTrackPos const& position, TrackRanges& ranges) const;
    double add_train(NLTrain* train, double overlap_length);
    void process_train(float time_step, NLTrain* train, double overlap_length);
    void update(float time_step);
    void update_scene_objects() const;
    void release_device_sounds();
    double find_trigger_distance() const;
    void start(engine::JobState* job, NLTrain* train, double train_overlap_length);
    void release_device_scene_objects();
    explicit NLSection(std::string const& name);
    ~NLSection() override;
    void release_devices();
    void assign_owner(NLCoaster const* owner, Track const* track);
    void create_devices(CoasterStyle* style);
    SectionSettings const* section_settings() const;
    void apply_transport_settings() const;
    bool has_devices() const;
    bool is_chain_lift() const;
    bool shows_anti_rollback(bool suppressed) const;
    bool has_friction_brakes() const;
    bool has_magnetic_brakes() const;
    bool has_friction_tires() const;
    bool has_linear_motors() const;
    bool is_block_capable() const;
    void apply_settings(SectionSettings const& settings);
    void control_brake(BrakeDevice* brake, NLCoaster const& owner, TrainOnSection const* overlapping, bool behind_brake_position, bool has_transport) const;
    void control_transport(TransportDevice* transport, NLCoaster const& owner, bool behind_brake_position) const;
    void control_lift(LiftDevice* lift, NLCoaster const& owner, TrainOnSection const* overlapping, float time_step);
    void drive_train_by_lift(NLTrain* train, LiftDevice const* drive, bool coupled, double share) const;
    void drive_train_by_transport(NLTrain* train, double share) const;
};
}
