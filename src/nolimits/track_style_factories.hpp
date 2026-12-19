#pragma once

#include "nolimits/track_style.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {

std::shared_ptr<TrackStyle> create_wooden_track_style(TrackStyleId track_style_id);

}
