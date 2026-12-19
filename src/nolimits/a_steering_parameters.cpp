#include "nolimits/a_steering_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"

namespace nolimits {
void ASteeringParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    coupler_offset = {};
    zero_gear_offset_z = 1;
    gear_offset_z = 1;
    yaw_offset_x = 0.5;
    pitch_offset_y = 0;
    half_wheel_offset_z = 0;
    steering_bar_offset_x = 0;
    steering_bar_offset_z = 0;
    has_steering_bar = false;
    mirrored_zero_gear_steering_bar = false;
    switch_pitch_pivot = false;
    element.get_tag_double("coupleroffsetx", coupler_offset.x);
    element.get_tag_double("coupleroffsety", coupler_offset.y);
    element.get_tag_double("coupleroffsetz", coupler_offset.z);
    element.get_tag_double("zerogearoffsetz", zero_gear_offset_z);
    element.get_tag_double("gearoffsetz", gear_offset_z);
    element.get_tag_double("yawoffsetx", yaw_offset_x);
    element.get_tag_double("pitchoffsety", pitch_offset_y);
    element.get_tag_double("halfwheeloffsetz", half_wheel_offset_z);
    element.get_tag_double("steeringbaroffsetx", steering_bar_offset_x);
    element.get_tag_double("steeringbaroffsetz", steering_bar_offset_z);
    element.get_tag_bool("hassteeringbar", has_steering_bar);
    element.get_tag_bool("mirroredzerogearsteeringbar", mirrored_zero_gear_steering_bar);
    element.get_tag_bool("switchpitchpivot", switch_pitch_pivot);
}
}
