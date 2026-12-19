#include "nolimits/tunnel_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"

namespace nolimits {
void TunnelParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    rect_width = 4.0f;
    rect_height = 4.0f;
    rect_center_x = 0.0f;
    rect_center_y = 0.0f;
    round_radius = 2.0f;
    round_center_x = 0.0f;
    round_center_y = 0.0f;
    rect_force_banking = false;
    auto const read = [&element](char const* name, float& destination) {
        auto value = 0.0;
        if (element.get_tag_double(name, value)) {
            destination = static_cast<float>(value);
        }
    };
    read("rectwidth", rect_width);
    read("rectheight", rect_height);
    read("rectcenterx", rect_center_x);
    read("rectcentery", rect_center_y);
    read("roundradius", round_radius);
    read("roundcenterx", round_center_x);
    read("roundcentery", round_center_y);
    element.get_tag_bool("rectforcebanking", rect_force_banking);
}
}
