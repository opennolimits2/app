#include "nolimits/section_separator_point.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/track_trigger.hpp"

#include <string>

namespace nolimits {
SectionSeparatorPoint::SectionSeparatorPoint(double vertex_span_position, std::string const& name)
    : SegmentSeparatorPoint(vertex_span_position), section(name) {
}

SectionSeparatorPoint* SectionSeparatorPoint::as_section_separator_point() {
    return this;
}
}
