#include "nolimits/track_segmentation.hpp"

#include "engine/allege.hpp"
#include "nolimits/brake_device.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/device.hpp"
#include "nolimits/section.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

namespace nolimits {
Segment* TrackSegmentation::segment_at(StepCoord coord) const {
    auto count = static_cast<std::int32_t>(segments.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* segment = segments[index];
        if (segment->range.contains(coord)) {
            return segment;
        }
    }
    return nullptr;
}

std::int32_t TrackSegmentation::segment_index(Segment const* segment) const {
    auto const stored_segment = std::find(segments.begin(), segments.end(), segment);
    if (stored_segment == segments.end()) {
        return -1;
    }
    return static_cast<std::int32_t>(stored_segment - segments.begin());
}

void TrackSegmentation::append_segment(Segment* segment, StepCoord start) {
    segments.push_back(segment);
    segment->range.range_start = start;
}

void TrackSegmentation::append_section(NLSection* section, StepCoord start) {
    sections.push_back(section);
    section->range.range_start = start;
}

NLSection* TrackSegmentation::previous_section(NLSection const* section) const {
    auto const found = std::find(sections.begin(), sections.end(), section);
    if (found == sections.end()) {
        return nullptr;
    }
    if (found != sections.begin()) {
        return *(found - 1);
    }
    if (closed_circuit) {
        return sections.back();
    }
    return nullptr;
}

NLSection* TrackSegmentation::next_section(NLSection const* section) const {
    auto const found = std::find(sections.begin(), sections.end(), section);
    if (found == sections.end()) {
        return nullptr;
    }
    auto next = found + 1;
    if (next == sections.end() && closed_circuit) {
        next = sections.begin();
    }
    if (next == sections.end()) {
        return nullptr;
    }
    return *next;
}

void TrackSegmentation::collect_section_segments(NLSection const* section, std::vector<Segment*>& collected) const {
    collected.clear();
    ASSERT(std::find(sections.begin(), sections.end(), section) != sections.end());
    auto const section_start = section->range.wrapped_start();
    auto const count = static_cast<std::int32_t>(segments.size());
    if (count >= 1) {
        auto const limit = static_cast<std::uint32_t>(count);
        StepCoord chain_end = {};
        auto first = true;
        for (std::uint32_t index = 0; index != limit; ++index) {
            auto* const segment = segments[index];
            if (segment->section != section) {
                continue;
            }
            auto const start = segment->range.wrapped_start();
            if (first || start.value == section_start.value) {
                chain_end = start;
            }
            first = false;
        }
        for (std::uint32_t index = 0; index != limit;) {
            auto* const segment = segments[index];
            if (segment->section == section && std::find(collected.begin(), collected.end(), segment) == collected.end() &&
                segment->range.wrapped_start().value == chain_end.value) {
                collected.push_back(segment);
                chain_end = segment->range.wrapped_end();
                index = 0;
                continue;
            }
            ++index;
        }
    }
    ASSERT(!collected.empty());
}

NLSection* TrackSegmentation::section_at(StepCoord coord) const {
    auto count = static_cast<std::int32_t>(sections.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto* section = sections[index];
        if (section->range.contains(coord)) {
            return section;
        }
    }
    return nullptr;
}
}
