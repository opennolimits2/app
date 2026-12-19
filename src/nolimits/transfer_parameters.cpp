#include "nolimits/transfer_parameters.hpp"

#include "engine/job_state.hpp"
#include "engine/xml.hpp"

namespace nolimits {
void TransferParameters::parse(engine::JobState const*, engine::XMLTagElement const& element) {
    switch_y = -0.2;
    y = -0.2;
    extra_width = 1.2;
    track_mount_y = 0;
    track_mount = false;
    element.get_tag_double("y", y);
    if (!element.get_tag_double("switchy", switch_y)) {
        switch_y = y;
    }
    element.get_tag_double("extrawidth", extra_width);
    auto const* track_mount_element = element.find_tag_element("trackmount");
    if (track_mount_element == nullptr) {
        return;
    }
    track_mount = true;
    track_mount_element->get_tag_double("y", track_mount_y);
}
}
