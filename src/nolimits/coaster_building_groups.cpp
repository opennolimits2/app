#include "nolimits/building_group.hpp"

#include "engine/angle.hpp"
#include "engine/graph_tools.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/log_function.hpp"
#include "engine/matrix.hpp"
#include "engine/scalar_math.hpp"
#include "engine/vector.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/ride.hpp"
#include "nolimits/section.hpp"
#include "nolimits/station_layout.hpp"
#include "nolimits/structure_frame.hpp"
#include "nolimits/track_distance.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace nolimits {
namespace {
constexpr auto LEVEL_PITCH_LIMIT = engine::radians(45.0f);
constexpr auto MINUS_HALF_PI = engine::radians(-90.0);
constexpr auto PARALLEL_ANGLE_TOLERANCE = engine::radians(2.0);
constexpr auto PARALLEL_HEIGHT_TOLERANCE = 0.2;
constexpr auto STORAGE_MINIMUM_DISTANCE = 0.1;
constexpr auto FLOAT_MAXIMUM_AS_DOUBLE = static_cast<double>(FLT_MAX);
constexpr auto GROUP_MINIMUM_LENGTH = 0x1p-22;
constexpr double LENGTH_TOLERANCE = 0.5;
constexpr double STORAGE_MAXIMUM_DISTANCE = 10.0;
constexpr double STATION_MAXIMUM_DISTANCE = 20.0;
constexpr auto MULTIPLE_STORAGES_TEXT = "Coaster has multiple (%zu) storages with buildings. Checking for parallel storages now...\n";
constexpr auto FOUND_STORAGE_TEXT = "Found storage with %zu track%s\n";

struct SectionLocalPosition {
    NLSection* section = nullptr;
    float distance_along = 0;
};

struct SectionLocalPositionLess {
    bool operator()(SectionLocalPosition const& left, SectionLocalPosition const& right) const {
        return left.distance_along < right.distance_along;
    }
};

struct FramePairSample {
    double distance = 0;
    bool aligned = false;
    float local_x = 0;
};

enum class BuildingGroupSide {
    undecided,
    non_positive_local_x,
    positive_local_x,
};

void remove_roll_when_flat(engine::Matrix4x3rm<float>& frame) {
    auto const pitch = std::fabs(std::atan2(-frame.rows[1][2], std::sqrt(frame.rows[0][2] * frame.rows[0][2] + frame.rows[2][2] * frame.rows[2][2])));
    if (pitch < LEVEL_PITCH_LIMIT) {
        remove_frame_roll(frame);
    }
}

engine::Matrix4x3rm<float> flat_section_frame(NLSection const* section, double distance_fraction) {
    SectionOrSegment const& base = *section;
    auto const along = base.advance_from_start(TrackTrace::center, false, distance_fraction * base.length(TrackTrace::center), 0.0);
    engine::Matrix4x3rm<float> frame;
    base.track()->single_precision_frame_at_distance(TrackTrace::station_spline, along, false, frame);
    remove_roll_when_flat(frame);
    return frame;
}

engine::Matrix4x3rm<float> leveled_section_frame(NLSection const* section, double distance) {
    engine::Matrix4x3rm<float> frame;
    section->track()->single_precision_frame_at_distance(TrackTrace::station_spline, distance, false, frame);
    auto const pitch = std::atan2(-frame.rows[1][2], std::sqrt(frame.rows[0][2] * frame.rows[0][2] + frame.rows[2][2] * frame.rows[2][2]));
    if (std::fabs(pitch) < LEVEL_PITCH_LIMIT) {
        remove_frame_roll(frame);
    }
    return frame;
}

double section_boundary(NLSection const* section, double length, std::int32_t index, std::int32_t count) {
    auto const& range = (*section);
    auto const track_length = range.track()->trace_length(TrackTrace::center);
    return segment_boundary_position(index, count, track_length, length, range.start_distance(TrackTrace::center), range.end_distance(TrackTrace::center));
}

FramePairSample compare_section_frames(engine::Matrix4x3rm<float> const& frame_a, engine::Matrix4x3rm<float> const& frame_b, double minimum_distance,
                                       double maximum_distance, double angle_tolerance, double height_tolerance) {
    auto const position_a = engine::to_translation(frame_a);
    auto const position_b = engine::to_translation(frame_b);
    auto const negated_axis_a = engine::negated_depth_axis(frame_a);
    auto const negated_axis_b = engine::negated_depth_axis(frame_b);
    auto const difference = engine::Vector3<float>{.x = position_a.x - position_b.x, .y = position_a.y - position_b.y, .z = position_a.z - position_b.z};
    auto const distance = engine::length(difference);
    auto const direction = engine::normalized(difference);
    auto const distance_as_double = static_cast<double>(distance);
    auto const distance_in_range = !(distance_as_double < minimum_distance) && !(distance_as_double > maximum_distance);
    auto const first_angle_fits = !(std::fabs(engine::angle_between(direction, negated_axis_a, true) + MINUS_HALF_PI) > angle_tolerance);
    auto const second_angle_fits = !(std::fabs(engine::angle_between(direction, negated_axis_b, true) + MINUS_HALF_PI) > angle_tolerance);
    auto const axes_fit = !(engine::angle_between(negated_axis_a, negated_axis_b, true) > angle_tolerance);
    auto const height_fits = !(static_cast<double>(std::fabs(position_a.y - position_b.y)) > height_tolerance);
    auto inverse = frame_a;
    inverse.invert_rigid();
    engine::Vector3<float> local_position;
    engine::transform_point_matrix4x3rm_dispatched(inverse, position_b, local_position);
    return {
        .distance = distance_as_double,
        .aligned = distance_in_range && first_angle_fits && second_angle_fits && axes_fit && height_fits,
        .local_x = local_position.x,
    };
}
}

bool sections_are_parallel(NLSection const* first, NLSection const* second, double tolerance, double maximum_distance, double minimum_distance,
                           double angle_tolerance, double height_tolerance) {
    if (first == second) {
        return false;
    }
    auto const first_length = first->SectionOrSegment::length(TrackTrace::center);
    auto const second_length = second->SectionOrSegment::length(TrackTrace::center);
    if (!(std::fabs(first_length - second_length) <= tolerance)) {
        return false;
    }
    auto const longer_length = first_length < second_length ? second_length : first_length;
    auto const rounded = engine::round_to_integer(longer_length);
    auto const count = rounded > 1 ? rounded : 1;
    auto side = BuildingGroupSide::undecided;
    std::uint32_t index = 0;
    while (true) {
        auto const first_position = section_boundary(first, first_length, static_cast<std::int32_t>(index), count);
        auto const second_position = section_boundary(second, second_length, static_cast<std::int32_t>(index), count);
        auto const frame_a = leveled_section_frame(first, first_position);
        auto const frame_b = leveled_section_frame(second, second_position);
        auto const sample = compare_section_frames(frame_a, frame_b, minimum_distance, maximum_distance, angle_tolerance, height_tolerance);
        auto const current_side = sample.local_x > 0 ? BuildingGroupSide::positive_local_x : BuildingGroupSide::non_positive_local_x;
        auto const consistent = (side == BuildingGroupSide::undecided || side == current_side) && sample.aligned;
        if (side == BuildingGroupSide::undecided) {
            side = current_side;
        }
        if (index >= static_cast<std::uint32_t>(count)) {
            return consistent;
        }
        ++index;
        if (!consistent) {
            return false;
        }
    }
}

NLSection* find_parallel_station(NLSection* section, std::vector<NLSection*> const* stations, bool* is_first, std::int32_t* segment_count_out) {
    auto const section_length = section->SectionOrSegment::length(TrackTrace::center);
    if (stations->empty()) {
        return nullptr;
    }
    auto const choice = section->settings.station_display;
    if (choice > StationBuildingOption::no_roof) {
        return nullptr;
    }
    auto best_side = BuildingGroupSide::undecided;
    std::int32_t best_count = 0;
    NLSection* best_section = nullptr;
    auto best_distance = FLOAT_MAXIMUM_AS_DOUBLE;
    auto const total = stations->size();
    for (std::size_t position = 0; position != (total > 1 ? total : 1); ++position) {
        auto* const other = (*stations)[position];
        if (other == section) {
            continue;
        }
        if (other->settings.station_display != choice) {
            continue;
        }
        auto const other_length = other->SectionOrSegment::length(TrackTrace::center);
        if (!(std::fabs(section_length - other_length) <= LENGTH_TOLERANCE)) {
            continue;
        }
        auto const section_count = StationLayout::rounded_segment_count(segment_count(SegmentRounding::nearest, section_length, 1.0));
        auto const other_count = StationLayout::rounded_segment_count(segment_count(SegmentRounding::nearest, other_length, 1.0));
        auto const count = section_count > other_count ? section_count : other_count;
        auto aligned = true;
        auto closest = FLOAT_MAXIMUM_AS_DOUBLE;
        auto side = BuildingGroupSide::undecided;
        if (count >= 0) {
            std::int32_t index = 0;
            while (true) {
                auto const section_position = section_boundary(section, section_length, index, count);
                auto const other_position = section_boundary(other, other_length, index, count);
                auto const frame_a = leveled_section_frame(section, section_position);
                auto const frame_b = leveled_section_frame(other, other_position);
                auto const sample = compare_section_frames(frame_a, frame_b, -std::numeric_limits<double>::infinity(), STATION_MAXIMUM_DISTANCE,
                                                           PARALLEL_ANGLE_TOLERANCE, PARALLEL_HEIGHT_TOLERANCE);
                closest = closest > sample.distance ? sample.distance : closest;
                auto const current_side = sample.local_x > 0 ? BuildingGroupSide::positive_local_x : BuildingGroupSide::non_positive_local_x;
                aligned = (side == BuildingGroupSide::undecided || side == current_side) && sample.aligned;
                if (side == BuildingGroupSide::undecided) {
                    side = current_side;
                }
                if (index >= count) {
                    break;
                }
                ++index;
                if (!aligned) {
                    break;
                }
            }
        }
        if (!aligned) {
            continue;
        }
        if (closest < best_distance) {
            best_side = side;
            best_count = count;
            best_distance = closest;
            best_section = other;
        }
    }
    if (best_section == nullptr) {
        return nullptr;
    }
    *is_first = best_side == BuildingGroupSide::non_positive_local_x;
    *segment_count_out = best_count;
    return best_section;
}

void NLCoaster::collect_building_groups(std::vector<BuildingGroup>* groups) const {
    std::vector<NLSection*> storages;
    groups->clear();
    auto const track_count = static_cast<std::uint32_t>(tracks.size());
    if (static_cast<std::int32_t>(track_count) >= 1) {
        for (std::uint64_t track_position = 0; track_position != track_count; ++track_position) {
            auto const& sections = track_at(static_cast<std::uint32_t>(track_position)).segmentation()->sections;
            for (auto* const section : sections) {
                if (section->settings.type != SectionType::storage || section->settings.storage_building == 0) {
                    continue;
                }
                storages.push_back(section);
            }
        }
    }
    auto const storage_count = storages.size();
    if (storage_count > 1) {
        engine::log_at_level(engine::LogLevel::notice)(MULTIPLE_STORAGES_TEXT, storage_count);
    }
    for (std::size_t position = 0; position != storage_count;) {
        auto* const section = storages[position];
        auto const choice = section->settings.storage_building;
        BuildingGroup candidate;
        candidate.sections.push_back(section);
        ++position;
        for (auto other_position = position; other_position != storage_count; ++other_position) {
            auto* const other = storages[other_position];
            if (other->settings.storage_building != choice) {
                continue;
            }
            if (sections_are_parallel(section, other, LENGTH_TOLERANCE, STORAGE_MAXIMUM_DISTANCE, STORAGE_MINIMUM_DISTANCE, PARALLEL_ANGLE_TOLERANCE,
                                      PARALLEL_HEIGHT_TOLERANCE)) {
                candidate.sections.push_back(other);
            }
        }
        groups->push_back(candidate);
    }
    if (groups->size() >= 2) {
        auto upper = groups->size();
        while (true) {
            auto const current_index = upper - 1;
            auto const& current_sections = (*groups)[current_index].sections;
            auto const current_count = current_sections.size();
            if (current_count != 0) {
                std::vector<NLSection*>* merge_target = nullptr;
                for (std::size_t member = 0; member != current_count && merge_target == nullptr; ++member) {
                    auto* const member_section = current_sections[member];
                    for (std::size_t earlier = 0; earlier != current_index; ++earlier) {
                        auto& earlier_sections = (*groups)[earlier].sections;
                        if (std::find(earlier_sections.begin(), earlier_sections.end(), member_section) != earlier_sections.end()) {
                            merge_target = &earlier_sections;
                            break;
                        }
                    }
                }
                if (merge_target != nullptr) {
                    for (std::size_t member = 0; member != current_count; ++member) {
                        auto* const member_section = current_sections[member];
                        if (std::find(merge_target->begin(), merge_target->end(), member_section) != merge_target->end()) {
                            continue;
                        }
                        merge_target->push_back(member_section);
                    }
                    groups->erase(groups->begin() + static_cast<std::ptrdiff_t>(current_index));
                }
            }
            upper = current_index;
            if (upper <= 1) {
                break;
            }
        }
    }
    if (groups->empty()) {
        return;
    }
    std::vector<SectionLocalPosition> locals;
    for (std::size_t group_position = 0; group_position != groups->size(); ++group_position) {
        auto& group = (*groups)[group_position];
        auto const size = group.sections.size();
        engine::log_at_level(engine::LogLevel::notice)(FOUND_STORAGE_TEXT, size, size > 1 ? "s" : "");
        if (size >= 2) {
            locals.resize(size);
            auto* const first = group.sections[0];
            locals[0].section = first;
            auto first_frame = leveled_section_frame(first, first->start_distance(TrackTrace::center));
            locals[0].distance_along = 0.0f;
            engine::Matrix4x3rm<float> inverse;
            first_frame.invert_affine_into(inverse);
            for (std::size_t member = 1; member != size; ++member) {
                auto* const other = group.sections[member];
                locals[member].section = other;
                auto const other_frame = leveled_section_frame(other, other->start_distance(TrackTrace::center));
                engine::Vector3<float> local_position;
                engine::transform_point_matrix4x3rm_dispatched(inverse, engine::to_translation(other_frame), local_position);
                locals[member].distance_along = local_position.x;
            }
            std::sort(locals.begin(), locals.end(), SectionLocalPositionLess{});
            for (std::size_t member = 0; member != size; ++member) {
                group.sections[member] = locals[member].section;
            }
        }
        group.analyze();
    }
}

void BuildingGroup::frame_at(engine::Matrix4x3rm<float>* frame, double distance, double section_position) const {
    auto const length = average_length;
    if (sections.empty() || !(length >= GROUP_MINIMUM_LENGTH)) {
        *frame = {{{{1.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f, 0.0f}}}};
        return;
    }
    auto const last_index = static_cast<double>(sections.size() - 1);
    auto const limited_position = last_index > section_position ? section_position : last_index;
    auto const position = section_position > 0.0 ? limited_position : 0.0;
    auto const limited_distance = length > distance ? distance : length;
    auto const along = distance > 0.0 ? limited_distance : 0.0;
    auto const lower_index = std::floor(position);
    auto const fraction = position - lower_index;
    auto const distance_fraction = along / length;
    if (fraction == 0) {
        auto const* const section = sections[static_cast<std::size_t>(engine::round_to_integer(lower_index))];
        SectionOrSegment const& base = *section;
        auto const distance_on_section = base.advance_from_start(TrackTrace::center, false, distance_fraction * base.length(TrackTrace::center), 0.0);
        base.track()->single_precision_frame_at_distance(TrackTrace::station_spline, distance_on_section, false, *frame);
        remove_roll_when_flat(*frame);
        return;
    }
    auto const upper_index = std::ceil(position);
    auto const* const lower = sections[static_cast<std::size_t>(engine::round_to_integer(lower_index))];
    auto const* const upper = sections[static_cast<std::size_t>(engine::round_to_integer(upper_index))];
    auto const lower_frame = flat_section_frame(lower, distance_fraction);
    auto const upper_frame = flat_section_frame(upper, distance_fraction);
    engine::GraphTools::slerp_frames(*frame, lower_frame, upper_frame, static_cast<float>(fraction));
}
}
