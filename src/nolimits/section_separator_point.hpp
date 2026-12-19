#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/section.hpp"
#include "nolimits/segment_separator_point.hpp"
#include "nolimits/supports.hpp"

#include <string>

namespace nolimits {
struct SegmentSeparatorPoint;
struct SectionSeparatorPoint;

struct SectionSeparatorPoint : SegmentSeparatorPoint {
    SectionSeparatorPoint(double vertex_span_position, std::string const& name);
    SectionSeparatorPoint* as_section_separator_point() override;

    NLSection section;
};
}
