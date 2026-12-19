#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/box_spine_settings.hpp"

#include <cstdint>

namespace nolimits {

struct Track;
struct TrackSegmentBuildContext;

enum class SpineMaterialSource {
    main,
    tie,
    rail,
    unpainted_tie,
};

}
