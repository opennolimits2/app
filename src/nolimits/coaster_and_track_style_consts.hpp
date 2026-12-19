#pragma once

#include "nolimits/track_slot_build.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct JobState;
struct XMLTagElement;
}

namespace nolimits {
enum class ConstsTypeCategory {
    none,
    brake,
    transport,
};

struct ConstsType {
    std::string name;
    std::string modules;
    ConstsTypeCategory category = ConstsTypeCategory::none;
    bool gap_seen = false;
    bool start_end_gap_seen = false;
    bool tie_intersect_gap_seen = false;
    bool tie_intersect_offset_seen = false;
    bool catwalks_up_intersect_gap_seen = false;
    bool gap_when_transport_a_seen = false;
    bool gap_when_transport_b_seen = false;
    bool sub_segmentation_seen = false;
    bool long_segmentation_seen = false;
    bool shape_seen = false;
    bool modules_seen = false;
    bool rasc_intersect_gap_seen = false;
    bool rasc_intersect_offset_seen = false;
    double gap = 0;
    double start_end_gap = 0;
    double tie_intersect_gap = 0;
    double tie_intersect_offset = 0;
    double catwalks_up_intersect_gap = 0;
    double gap_when_transport_a = 0;
    double gap_when_transport_b = 0;
    double rasc_intersect_gap = 0;
    double rasc_intersect_offset = 0;
    bool sub_segmentation = false;
    LongSegmentation long_segmentation = LongSegmentation::none;
    BrakeShape brake_shape = BrakeShape::none;
    TransportShape transport_shape = TransportShape::none;

    bool parse_property(engine::JobState& job, engine::XMLTagElement const& element);

private:
    static bool parse_bool_property(engine::JobState& job, engine::XMLTagElement const& element, bool& seen, bool& value);
    bool parse_long_segmentation(engine::JobState& job, engine::XMLTagElement const& element);
    bool parse_shape_property(engine::JobState& job, engine::XMLTagElement const& element);
};

struct ConstsStyle {
    std::string name;
    std::vector<ConstsType> types;
    bool track_seen = false;

    bool parse_type(engine::JobState& job, engine::XMLTagElement const& type_tag);
};

using ConstsStyleTree = std::map<std::string, ConstsStyle, std::less<>>;

struct CoasterAndTrackStyleConsts {
    ConstsStyleTree styles;

    CoasterAndTrackStyleConsts();
    ConstsType const* find_consts_type(char const* style_name, char const* type_name, ConstsTypeCategory category) const;

private:
    static void parse_consts_file(engine::JobState& job, ConstsStyleTree& parsed_styles);
    static bool parse_style(engine::JobState& job, engine::XMLTagElement const& style_tag, ConstsStyleTree& parsed_styles);
};

std::shared_ptr<CoasterAndTrackStyleConsts> find_coaster_and_track_style_consts();
}
