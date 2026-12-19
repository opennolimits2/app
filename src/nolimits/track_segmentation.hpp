#pragma once

#include "nolimits/step_coord.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {

struct Segment;
struct NLSection;

struct TrackSegmentation {
    std::vector<Segment*> segments;
    std::vector<NLSection*> sections;
    bool closed_circuit = false;

    Segment* segment_at(StepCoord coord) const;
    std::int32_t segment_index(Segment const* segment) const;
    NLSection* section_at(StepCoord coord) const;
    void append_segment(Segment* segment, StepCoord start);
    void append_section(NLSection* section, StepCoord start);
    void collect_section_segments(NLSection const* section, std::vector<Segment*>& segments) const;
    NLSection* previous_section(NLSection const* section) const;
    NLSection* next_section(NLSection const* section) const;
};

}
