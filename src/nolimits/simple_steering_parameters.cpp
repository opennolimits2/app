#include "nolimits/simple_steering_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"

namespace nolimits {
void SimpleSteeringParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    coupler_offset = {};
    zero_gear_offset_z = 1;
    gear_offset_z = 1;
    half_wheel_offset_z = 0;
    pitch_offset_y = 0;
    element.get_tag_double("coupleroffsetx", coupler_offset.x);
    element.get_tag_double("coupleroffsety", coupler_offset.y);
    element.get_tag_double("coupleroffsetz", coupler_offset.z);
    element.get_tag_double("zerogearoffsetz", zero_gear_offset_z);
    element.get_tag_double("gearoffsetz", gear_offset_z);
    element.get_tag_double("pitchoffsety", pitch_offset_y);
    element.get_tag_double("halfwheeloffsetz", half_wheel_offset_z);
}
}
