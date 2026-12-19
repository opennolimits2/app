#pragma once

#include "nolimits/section.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace nolimits {
struct SegmentSectionPart {
    Segment segment;
    NLSection section;
};

}
