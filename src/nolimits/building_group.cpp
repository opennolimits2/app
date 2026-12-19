#include "nolimits/building_group.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/section.hpp"
#include "nolimits/track_end_connection.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
bool is_storage_of_choice(NLSection const* candidate, std::uint8_t choice) {
    return candidate->settings.type == SectionType::storage && candidate->settings.storage_building == choice;
}
}

void BuildingGroup::analyze() {
    average_length = 0;
    all_start_track = true;
    all_end_track = true;
    storage_before = false;
    storage_after = false;
    if (sections.empty()) {
        return;
    }
    auto const section_count = sections.size();
    for (std::size_t group_index = 0; group_index != (section_count > 1 ? section_count : 1); ++group_index) {
        auto* const section = sections[group_index];
        auto const choice = section->settings.storage_building;
        average_length = section->SectionOrSegment::length(TrackTrace::center) + average_length;
        auto const& track_sections = section->track()->segmentation()->sections;
        auto const count = static_cast<std::uint32_t>(track_sections.size());
        auto const signed_count = static_cast<std::int32_t>(count);
        if (count != 0) {
            if (signed_count > 0) {
                if (track_sections[0] == section && signed_count >= 2 && is_storage_of_choice(track_sections[1], choice)) {
                    storage_after = true;
                }
                for (std::uint64_t position = 0; position != count - 1; ++position) {
                    if (track_sections[position + 1] != section) {
                        continue;
                    }
                    if (is_storage_of_choice(track_sections[position], choice)) {
                        storage_before = true;
                    }
                    if (static_cast<std::int64_t>(position + 1) < signed_count - 1 && is_storage_of_choice(track_sections[position + 2], choice)) {
                        storage_after = true;
                    }
                }
            }
            if (track_sections[0] != section) {
                all_start_track = false;
            }
            if (track_sections[static_cast<std::int64_t>(signed_count) - 1] != section) {
                all_end_track = false;
            }
        }
        if (!section->track()->previous_end_connection().is_empty()) {
            all_start_track = false;
        }
        if (!section->track()->next_end_connection().is_empty()) {
            all_end_track = false;
        }
    }
    average_length = average_length / static_cast<double>(section_count);
}
}
