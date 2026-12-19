#include "nolimits/mack_launch_track_style.hpp"

#include "nolimits/final_render_segment.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_segment_build_context.hpp"
#include "nolimits/track_style_slot_helpers.hpp"

#include <cstdint>

namespace nolimits {

engine::Vector3<double> MackLaunchTrackStyle::center_offset(Segment const*, std::int32_t) const {
    return constant_center_offset(-0.75);
}

}
