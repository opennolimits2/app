#include "engine/allege.hpp"
#include "nolimits/brake_settings_dialog.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/commands/section_settings_command.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section_position.hpp"
#include "nolimits/station_settings_dialog.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t NO_SECTION_POSITION = -1;

}

SectionPosition NLCoaster::find_section_position(NLSection const* section) const {
    auto const track_count = static_cast<std::int32_t>(tracks.size());
    if (track_count < 1) {
        return {NO_SECTION_POSITION, NO_SECTION_POSITION};
    }
    for (std::uint32_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
        ASSERT_VECTOR_INDEX(track_index, tracks.size());
        auto const& sections = tracks[track_index].segmentation()->sections;
        auto const section_count = static_cast<std::int32_t>(sections.size());
        for (std::uint32_t section_index = 0; section_count >= 1 && section_index != static_cast<std::uint32_t>(section_count); ++section_index) {
            if (sections[section_index] == section) {
                return {static_cast<std::int32_t>(track_index), static_cast<std::int32_t>(section_index)};
            }
        }
    }
    return {NO_SECTION_POSITION, NO_SECTION_POSITION};
}

void Editor::section_settings() {
    auto* const park = this->park.get();
    if (park == nullptr) {
        return;
    }
    auto* const coaster = this->coaster.get();
    if (coaster == nullptr) {
        return;
    }
    auto* const section = coaster->selected_segment_section();
    if (section == nullptr) {
        return;
    }
    if (section->settings.type == SectionType::track) {
        segment_settings();
        return;
    }
    auto const position = coaster->find_section_position(section);
    if (position.track_index == NO_SECTION_POSITION) {
        return;
    }
    auto const coaster_index = park->coaster_index(coaster);
    auto command = engine::IntrusivePointer<NLCommand>{new SectionSettingsCommand(park, coaster_index, position.track_index, position.section_index)};
    commit_reference(command.get());
}
}
