#include "nolimits/coaster_style.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/xml.hpp"
#include "nolimits/style_xml_flags.hpp"

#include <cmath>
#include <cstdint>
#include <string>

namespace nolimits {
void TrainShape::apply_wooden_friction_parameters() {
    low_air_drag_parameters = {0.017, 0.0, 0.00002};
    standard_air_drag_parameters = {0.017, 0.0001};
}

TrainShape::TrainShape() {
    reset();
}

void TrainShape::reset() {
    front_bumper_distance = 0.3;
    rear_bumper_distance = 0.3;
    third_trace_height = 0;
    fourth_trace_height = 0;
    heartline_offset = {};
    ride_view_offset = {};
    eye_offset = {.x = 0, .y = 0, .z = -1.0f};
    ride_exit_offset = {.x = -0.3f, .y = 0, .z = -1.0f};
    station_center_distance = 0;
    linear_drag_parameters = {0.026, 0.0011, 1.2e-05};
    low_air_drag_parameters = {0.026, 0.0, 2e-05};
    standard_air_drag_parameters = {0.026, 0.0001};
    roughness_factor = 1.0f;
    max_shuffle_angle = 3.0f;
    alternative_eye_offset = {.x = 0, .y = 0, .z = 0};
    typical_car_count = 6;
    train_type = TrainBuilderType::unset;
    relative_ride_exit = false;
    flyer_type = FlyerType::none;
    rolling_sound_type = RollingSoundType::steel;
    default_harness_sound = HarnessSound::mechanical;
    default_train_style = TrainStyle::standard;
    default_train_sound_set = TrainSoundSet::standard;
    alternative_eye_offset_used = false;
    new_harness_animation_reversed = false;
    has_zero_car = false;
    has_steering_zero_car = false;
    fixed_car_count = false;
    no_look_ahead_view = false;
    has_accent_color = false;
    has_second_accent_color = false;
    has_wheel_color = false;
    has_second_wheel_color = false;
    has_chassis_color = true;
    has_floor_color = false;
    has_blend_diffuse_color = false;
    accent_color_title.assign("Accent");
    second_accent_color_title.assign("Accent 2");
    wheel_color_title.assign("Wheels");
    second_wheel_color_title.assign("Guide Wheels");
    floor_color_title.assign("Floor");
    lowered_seats_object.text.clear();
    raised_seats_object.text.clear();
    for (auto& wheel_object : wheel_objects) {
        wheel_object.text.clear();
    }
}

namespace {
constexpr std::int32_t MAXIMUM_TYPICAL_CAR_COUNT = 0xff;

void read_non_negative_distance(engine::XMLTagElement const& element, char const* name, double& distance) {
    if (element.get_tag_double(name, distance) && distance < 0.0) {
        distance = 0.0;
    }
}

void read_friction_parameter(engine::XMLTagElement const& element, char const* name, double& parameter) {
    if (!element.get_tag_double(name, parameter)) {
        return;
    }
    if (std::isnan(parameter)) {
        return;
    }
    parameter = parameter > 0.0 ? parameter : 0.0;
}
}

void TrainShape::parse(engine::JobState& job_state, engine::XMLTagElement const& element) {
    std::string ride_exit_type;
    reset();
    read_non_negative_distance(element, "frontbumperdist", front_bumper_distance);
    read_non_negative_distance(element, "rearbumperdist", rear_bumper_distance);
    std::int32_t car_count;
    if (element.get_tag_int32("typicalcarcount", car_count)) {
        auto const limited = car_count < MAXIMUM_TYPICAL_CAR_COUNT ? car_count : MAXIMUM_TYPICAL_CAR_COUNT;
        typical_car_count = static_cast<std::uint8_t>(limited > 1 ? limited : 1);
    }
    read_flag(element, "haszerocar", has_zero_car);
    read_flag(element, "hassteeringzerocar", has_steering_zero_car);
    read_flag(element, "fixedcarcount", fixed_car_count);
    read_flag(element, "nolookaheadview", no_look_ahead_view);
    read_flag(element, "hasaccentcolor", has_accent_color);
    read_flag(element, "hasaccent2color", has_second_accent_color);
    read_flag(element, "haschassiscolor", has_chassis_color);
    read_flag(element, "haswheelcolor", has_wheel_color);
    read_flag(element, "haswheel2color", has_second_wheel_color);
    read_flag(element, "hasfloorcolor", has_floor_color);
    read_flag(element, "has_blend_diffuse_color", has_blend_diffuse_color);
    element.get_tag_text("accentcolortitle", accent_color_title);
    element.get_tag_text("accent2colortitle", second_accent_color_title);
    element.get_tag_text("wheelcolortitle", wheel_color_title);
    element.get_tag_text("wheel2colortitle", second_wheel_color_title);
    element.get_tag_text("floorcolortitle", floor_color_title);
    read_flag(element, "new_harness_animation_reversed", new_harness_animation_reversed);
    double value;
    if (element.get_tag_double("roughnessfactor", value)) {
        auto const roughness = static_cast<float>(value);
        roughness_factor = roughness < 0.0f ? 0.0f : roughness;
    }
    if (element.get_tag_double("maxshuffleangle", value)) {
        max_shuffle_angle = std::fabs(static_cast<float>(value));
    }
    element.get_tag_double("backboneoffsety", third_trace_height);
    element.get_tag_double("stationsplineoffsety", fourth_trace_height);
    element.get_tag_double("heartlineoffsetx", heartline_offset.x);
    element.get_tag_double("heartlineoffsety", heartline_offset.y);
    element.get_tag_double("rideviewoffsetx", ride_view_offset.x);
    element.get_tag_double("rideviewoffsety", ride_view_offset.y);
    eye_offset.y = static_cast<float>(ride_view_offset.y);
    if (element.get_tag_double("flybyoffsetx", value)) {
        eye_offset.x = static_cast<float>(value);
    }
    if (element.get_tag_double("flybyoffsety", value)) {
        eye_offset.y = static_cast<float>(value);
    }
    if (element.get_tag_double("flybyoffsetz", value)) {
        eye_offset.z = static_cast<float>(value);
    }
    if (element.get_tag_double("stationcenterdist", value)) {
        station_center_distance = static_cast<float>(value);
    }
    read_friction_parameter(element, "friction16param1", linear_drag_parameters[0]);
    read_friction_parameter(element, "friction16param2", linear_drag_parameters[1]);
    read_friction_parameter(element, "friction16param3", linear_drag_parameters[2]);
    read_friction_parameter(element, "friction20param1", low_air_drag_parameters[0]);
    read_friction_parameter(element, "friction20param2", low_air_drag_parameters[1]);
    read_friction_parameter(element, "friction20param3", low_air_drag_parameters[2]);
    engine::Vector3<float> ride_exit_offset;
    if (element.get_tag_vector3("rideexitoffset", ride_exit_offset)) {
        this->ride_exit_offset = ride_exit_offset;
    }
    if (!element.get_tag_text("rideexittype", ride_exit_type)) {
        return;
    }
    if (ride_exit_type == "relative_to_seat") {
        relative_ride_exit = true;
        return;
    }
    if (ride_exit_type == "relative_to_center_station") {
        relative_ride_exit = false;
        return;
    }
    job_state.add_error("unknown ride exit type");
}
}
