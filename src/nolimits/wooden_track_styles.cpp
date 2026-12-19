#include "nolimits/wooden_track_style.hpp"

#include "nolimits/special_track.hpp"
#include "nolimits/track.hpp"

#include <memory>

namespace nolimits {

std::shared_ptr<TrackStyle> create_wooden_track_style(TrackStyleId track_style_id) {
    return std::make_shared<WoodenTrackStyle>(track_style_id);
}
}
