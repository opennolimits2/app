#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"
#include "engine/vector.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_pair.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
struct CreationMeshBuilder;
struct StationGateExtents;

struct StationLayout {
    SectionOrSegment const* section = nullptr;
    SectionOrSegment const* parallel_section = nullptr;
    SectionOrSegment const* first_section = nullptr;
    SectionOrSegment const* second_section = nullptr;
    StationPair const* pair = nullptr;
    double first_trace_length = 0;
    double second_trace_length = 0;
    double first_length = 0;
    double second_length = 0;
    double first_start = 0;
    double second_start = 0;
    double first_end = 0;
    double second_end = 0;
    double upper_width = 0;
    double gate_x = 0;
    double post_x = 0;
    engine::Vector3<float> right_roof_edge;
    engine::Vector3<float> roof_apex;
    engine::Vector3<float> left_roof_edge;
    std::int32_t segment_count = 0;
    bool double_sided_entrance = false;
    bool has_parallel_section = false;
    bool section_is_first = false;
    bool section_is_second = false;
    bool roof_set = false;

    StationLayout(SectionOrSegment const* owner, StationPair const* station_pair);

    static std::int32_t rounded_segment_count(std::int32_t count);
    double segment_frame(engine::Matrix4x3rm<float>& frame, std::int32_t segment, std::int32_t count, bool leveled, bool between_tracks, double offset) const;
    void fraction_frame(engine::Matrix4x3rm<float>& frame, float fraction, bool leveled) const;
    double left_extent() const;
    double right_extent() const;
    float roof_height(float* extra, float x) const;
    void build_floor_walls(StationGateExtents* extents, CreationMeshBuilder* builder) const;

private:
    double span() const;
    std::vector<std::uint8_t> collect_wall_codes() const;
};
}
