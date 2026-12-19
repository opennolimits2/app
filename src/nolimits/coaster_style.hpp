#pragma once

#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/flyer_car_parameters.hpp"
#include "nolimits/harness_sound.hpp"
#include "nolimits/rolling_sound_type.hpp"
#include "nolimits/station_platform_part.hpp"
#include "nolimits/station_seat_locker_part.hpp"
#include "nolimits/coaster_and_track_style_consts.hpp"
#include "nolimits/coaster_style_id.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/slot_module_lists.hpp"
#include "nolimits/track_slot_build.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/tunnel_parameters.hpp"
#include "nolimits/station_parameters.hpp"
#include "nolimits/storage_parameters.hpp"
#include "nolimits/a_steering_parameters.hpp"
#include "nolimits/simple_steering_parameters.hpp"
#include "nolimits/transfer_parameters.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine {

struct JobState;
struct XMLTagElement;

}

namespace nolimits {

struct EditObjectMatrixStack;
struct Car;
struct Gear;
struct NLTrain;
struct Segment;
enum class TunnelType;
struct SectionSettings;

enum class HeartlineOffsetSource {
    center_of_rails = 0,
    style_heartline = 1,
    custom = 2,
};

enum class FlyerType {
    none,
    vekoma_flyer,
    band_m_flyer,
    swinging_car,
    arrow_4d_car,
    vekoma_mk1102_car,
};

struct BandMCatwalkSpine {
    double x = 0;
    double single_x = 0;
    double y = 0;
};

struct BandMCatwalkSupport {
    std::array<BandMCatwalkSpine, 8> spines = {};
    double relative_x = 0;
    double mini_catwalk_x = 1.0;
    double mini_catwalk_width = 0.1;
    bool mini_catwalk = false;

    BandMCatwalkSpine spine(std::int32_t slot) const;
};

struct EurofighterCatwalkSpine {
    double y = -0.1;
    double single_x = 0;
};

struct EurofighterCatwalkSupport {
    std::array<EurofighterCatwalkSpine, 8> spines = {};
    double flange_x = 0.5;
    double cross_tie_arm_y = 0;
    double cross_tie_width = 1.0;
    bool cross_tie_arm = false;
    bool spine_color = false;
    bool cross_tie = false;

    EurofighterCatwalkSpine spine(std::int32_t slot) const;
};

struct Box4dCatwalkSupport {
    double x = 0;
    double flange_x = 0;
    double cross_tie_width = 1.0;
    double lowered_y = 0;
    bool lowered = false;
    bool closed = false;
    bool cross_tie = false;
};

struct CatwalkParameters {
    double step_x = 0;
    double step_y = 0;
    double step_width = 0;
    std::unique_ptr<BandMCatwalkSupport> band_m_support;
    std::unique_ptr<EurofighterCatwalkSupport> eurofighter_support;
    std::unique_ptr<Box4dCatwalkSupport> box4d_support;
    bool left_steel_catwalk = false;
    bool right_steel_catwalk = false;
    bool double_railing = false;
    bool center_floor = false;
    bool top_floor = false;
    bool bminv_center_floor = false;
    bool spike_vertical = false;

    void parse(engine::JobState const* job_state, engine::XMLTagElement const& element);
    void parse_box4d_support(engine::XMLTagElement const& support_tag);
    void parse_eurofighter_support(engine::XMLTagElement const& support_tag);
    void parse_band_m_support(engine::XMLTagElement const& support_tag);
};

struct CoasterStyleOption {
    std::string name;
    std::string caption;
};

enum class TrainBuilderType {
    unset,
    type_one,
    simple_steering,
    a_steering,
    type_four,
    generic,
};

enum class TrainStyle {
    standard,
    scenic_railroad,
};

enum class TrainSoundSet {
    standard,
    experimental,
    scenic,
};

struct TrainShape {
    std::string accent_color_title;
    std::string second_accent_color_title;
    std::string wheel_color_title;
    std::string second_wheel_color_title;
    std::string floor_color_title;
    engine::FilePath lowered_seats_object;
    engine::FilePath raised_seats_object;
    std::array<engine::FilePath, 4> wheel_objects;
    SimpleSteeringParameters simple_steering = {.zero_gear_offset_z = 1, .gear_offset_z = 1};
    ASteeringParameters a_steering = {.zero_gear_offset_z = 1, .gear_offset_z = 1, .yaw_offset_x = 0.5};
    std::array<double, 6> swinging_car_parameters = {0.0, 1.4, 0.127, -0.457, 0.152, -1.061};
    FlyerCarParameters flyer_car_parameters = {.tilt_angle_degrees = 90.0,
                                                 .tilting_duration = 5.0,
                                                 .untilting_duration = 5.0,
                                                 .tilting_rate = 0.2,
                                                 .untilting_rate = 0.2};
    double front_bumper_distance = 0;
    double rear_bumper_distance = 0;
    double third_trace_height = 0;
    double fourth_trace_height = 0;
    engine::Vector2<double> heartline_offset;
    engine::Vector2<double> ride_view_offset;
    engine::Vector3<float> eye_offset;
    engine::Vector3<float> ride_exit_offset;
    float station_center_distance = 0;
    std::array<double, 3> linear_drag_parameters;
    std::array<double, 3> low_air_drag_parameters;
    std::array<double, 2> standard_air_drag_parameters;
    float roughness_factor = 0;
    float max_shuffle_angle = 0;
    engine::Vector3<float> alternative_eye_offset;
    std::uint8_t typical_car_count = 0;
    TrainBuilderType train_type = TrainBuilderType::unset;
    bool relative_ride_exit = false;
    FlyerType flyer_type = FlyerType::none;
    RollingSoundType rolling_sound_type = RollingSoundType::steel;
    HarnessSound default_harness_sound = HarnessSound::mechanical;
    TrainStyle default_train_style = TrainStyle::standard;
    TrainSoundSet default_train_sound_set = TrainSoundSet::standard;
    bool alternative_eye_offset_used = false;
    bool new_harness_animation_reversed = false;
    bool has_zero_car = false;
    bool has_steering_zero_car = false;
    bool fixed_car_count = false;
    bool no_look_ahead_view = false;
    bool has_accent_color = false;
    bool has_second_accent_color = false;
    bool has_wheel_color = false;
    bool has_second_wheel_color = false;
    bool has_chassis_color = false;
    bool has_floor_color = false;
    bool has_blend_diffuse_color = false;

    TrainShape();
    void reset();
    void parse(engine::JobState& job_state, engine::XMLTagElement const& element);
    void apply_wooden_friction_parameters();
};

struct CoasterStyle : std::enable_shared_from_this<CoasterStyle> {
    std::string name;
    std::string comment;
    engine::FilePath preview;
    engine::FilePath data_folder;
    engine::FilePath car_textures;
    double above_terrain_vertex_height = 0;
    TrainShape train_shape;
    TunnelParameters tunnel;
    StationParameters station;
    StorageParameters storage;
    CatwalkParameters lift_catwalk;
    CatwalkParameters other_catwalk;
    TransferParameters transfer;
    std::vector<CoasterStyleOption> options;
    CoasterStyleId style_id = CoasterStyleId::schwarzkopf_classic_looping;
    HeartlineOffsetSource default_heartline_offset_source = HeartlineOffsetSource::center_of_rails;
    bool new_specular = false;
    std::shared_ptr<TrackStyle> track_style;
    std::shared_ptr<CoasterAndTrackStyleConsts> coaster_and_track_style_consts;
    double four_dimensional_minimum_offset = 0;
    double four_dimensional_maximum_offset = 0;
    TrackStyleId default_track_style_id = TrackStyleId::schwarzkopf_classic;
    bool optional_style_file = false;
    bool available_in_demo = false;
    bool loaded = false;
    bool has_flyer_car_ride_control = false;
    bool four_dimensional = false;
    bool four_dimensional_limited = false;
    bool loading_completed = false;
    bool style_variant = false;

    CoasterStyle(CoasterStyleId style_id, TrackStyleId default_track_style_id, TrainBuilderType train_type, bool optional_style_file);
    virtual ~CoasterStyle();
    virtual void apply_four_dimensional_rotation(double parameter, double center, engine::Matrix4x3rm<float>& frame) const;
    virtual void add_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const;
    virtual void add_car_edit_objects(EditObjectMatrixStack* stack, Car const* car, std::uint64_t car_index, std::uint64_t car_count) const;
    virtual SlotModuleLists load_car_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index, std::int32_t car_count) const;
    virtual SlotModuleLists load_gear_modules(engine::JobState* job_state, OptionNames const* options, std::int32_t car_index, std::int32_t car_count) const;
    virtual engine::FilePath car_object_name(std::int32_t car_index, std::int32_t car_count) const;
    virtual engine::FilePath gear_object_name(std::int32_t car_index, std::int32_t car_count) const;
    virtual engine::FilePath car_modules_file_name(std::int32_t car_index, std::int32_t car_count) const;
    virtual engine::FilePath gear_modules_file_name(std::int32_t car_index, std::int32_t car_count) const;
    virtual void load_extra_objects();
    virtual void register_prefabs() const;
    virtual void station_platform_parts(std::int32_t car_count, std::vector<StationPlatformPart>& parts) const;
    virtual void station_seat_locker_parts(std::int32_t car_count, std::vector<StationSeatLockerPart>& parts) const;
    virtual bool is_brake_blocked(SectionSettings const* settings) const;
    virtual bool is_slot_excluded(Segment const* segment, double distance, double offset) const;
    virtual bool apply_default_colors(CoasterStyleSettings* settings) const;
    virtual double mapped_four_dimensional_parameter(double parameter, double center) const;
    virtual engine::FilePath style_file_name() const;
    virtual void complete_loading();
    virtual std::unique_ptr<NLTrain> create_train(std::uint8_t car_count);

    void ensure_loading_completed();
    void load(engine::JobState& job_state);
    bool parse_style_file(engine::JobState& job_state, engine::FilePath& path, bool optional_file);
    double limit_four_dimensional_parameter(double parameter, double center) const;
    bool option_texts(std::uint32_t index, std::string* name, std::string* text) const;
    std::int32_t car_texture_count() const;
    void add_standard_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const;
    void add_triangle_wheel_gear_edit_objects(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const;
    bool is_style_option_valid(char const* name);
    std::unique_ptr<NLTrain> create_simple_steering_train(std::int32_t car_count);
    std::unique_ptr<NLTrain> create_type_one_train(std::int32_t car_count);
    std::unique_ptr<NLTrain> create_type_four_train(std::int32_t car_count);
    std::unique_ptr<NLTrain> create_a_steering_train(std::int32_t car_count);
    std::unique_ptr<NLTrain> build_train(std::uint8_t car_count);
    std::shared_ptr<Car> make_first_car(std::int32_t index) const;
    std::shared_ptr<Car> make_following_car(std::int32_t first_index, std::int32_t counter) const;
    std::shared_ptr<Car> make_front_car(std::int32_t index) const;
    std::shared_ptr<Car> make_type_one_following_car(std::int32_t index) const;
    std::shared_ptr<Car> make_type_four_front_car(std::int32_t index) const;
    void resolve_wheel_paths(std::array<engine::FilePath, 4>& wheel_paths, engine::FilePath& resolved_path) const;
    float tunnel_opening_area(TunnelType state) const;
    std::shared_ptr<Gear> make_a_steering_gear(std::int32_t index, double half_bogie_spacing, double steering_bar_offset_z) const;
    std::shared_ptr<Gear> make_simple_steering_gear(std::int32_t index) const;

protected:
    struct PtcTrainParameters {
        std::shared_ptr<Car> (*make_car)(std::int32_t);
        double pivot_height;
        double gear_spacing;
        double coupler_gap;
        double coupler_run;
        double first_coupling_offset;
        double second_coupling_offset;
        std::array<double, 3> const* first_car_gear_spacings;
    };

    struct SimpleSteeringTrainParameters {
        std::shared_ptr<Car> (*make_car)(std::int32_t);
        double coupler_gap;
        double coupler_run;
        double first_coupling_offset;
        double second_coupling_offset;
    };

    struct BalancedTrainParameters {
        std::int32_t first_car_index;
        std::int32_t first_gear_index;
        std::int32_t second_gear_index;
        double pivot_height;
        double coupling_distance;
        double first_gear_offset;
        double gear_offset_step;
    };

    struct AverageTrainParameters {
        double (*rear_gear_offset)(CoasterStyle const& style, double offset);
        double (*first_carrier_offset)(CoasterStyle const& style);
        double (*second_carrier_offset)(CoasterStyle const& style);
        std::shared_ptr<Car> (*make_extra_car)(CoasterStyle const& style, std::shared_ptr<Car> const& car);
        double coupler_gap;
        double first_coupling_offset;
        double second_coupling_offset;
    };

    void add_gear_edit_objects_except_third_gears(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index, std::uint64_t gear_count) const;
    void add_triangle_wheel_gear_edit_objects_except_third_gears(EditObjectMatrixStack* stack, Gear const* gear, std::uint64_t gear_index,
                                                                 std::uint64_t gear_count) const;
    std::unique_ptr<NLTrain> create_ptc_train(std::uint8_t car_count, PtcTrainParameters const& parameters);
    std::unique_ptr<NLTrain> create_simple_steering_coupled_train(std::uint8_t car_count, SimpleSteeringTrainParameters const& parameters);
    std::unique_ptr<NLTrain> create_balanced_train(std::uint8_t car_count, BalancedTrainParameters const& parameters);
    std::unique_ptr<NLTrain> create_average_train(std::uint8_t car_count, AverageTrainParameters const& parameters);

private:
    template <auto object_name_method, auto modules_file_name_method>
    SlotModuleLists load_slot_module_lists(engine::JobState* job_state, OptionNames const* option_names, std::int32_t car_index, std::int32_t car_count) const;
    static void read_text_path(engine::XMLTagElement& tag, engine::FilePath& path, std::string& text);
    static void read_options(engine::XMLTagElement const& style_tag, std::vector<CoasterStyleOption>& parsed_options);
};

std::shared_ptr<CoasterStyle> find_coaster_style(CoasterStyleId style_id, bool fall_back_to_default);
void preload_default_coaster_style();
void assign_coaster_style_option_names(std::vector<std::string>& names, std::string const* first, std::string const* last);

}
