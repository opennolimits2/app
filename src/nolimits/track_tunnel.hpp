#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/section.hpp"

#include <cstdint>

namespace engine {

struct JobState;

}

namespace nolimits {

struct CoasterIntern;
struct PathTable;
struct Segment;
struct Track;
struct RefObjectList;
struct TunnelParameters;

enum class TunnelSurroundings {
    open_track,
    station,
    special_track,
};

TunnelSurroundings segment_tunnel_surroundings(Segment const* segment);


}
