#include "nolimits/commands/section_type_change_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/park.hpp"
#include "nolimits/section_type_change_record.hpp"
#include "nolimits/track_segmentation.hpp"

#include <cstddef>
#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t section_type_changes = 0x200;
}

SectionTypeChangeCommand::SectionTypeChangeCommand(Park* owner, std::int32_t index, SectionType type)
    : ParkCommand(owner), coaster_index(index), section_type(type) {
    auto coaster_reference = owner->retain_coaster(index);
    auto* const coaster = coaster_reference.get();
    auto const track_total = static_cast<std::int32_t>(coaster->tracks.size());
    for (std::int32_t track_position = 0; track_position < track_total; ++track_position) {
        auto const* const segmentation = coaster->checked_track(static_cast<std::uint64_t>(static_cast<std::int64_t>(track_position))).segmentation();
        auto const section_total = static_cast<std::int32_t>(segmentation->sections.size());
        for (std::int32_t section_position = 0; section_position < section_total; ++section_position) {
            auto* const section = segmentation->sections[static_cast<std::size_t>(static_cast<std::int64_t>(section_position))];
            if (!coaster->section_selected(section)) {
                continue;
            }
            records.push_back({.track_index = track_position, .section_index = section_position, .settings = section->settings});
        }
    }
    set_name("Change Section Type");
}

SectionTypeChangeCommand::~SectionTypeChangeCommand() = default;

bool SectionTypeChangeCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    if (records.empty()) {
        return false;
    }
    auto changed = false;
    for (auto const& record : records) {
        auto* const section = record.section_in(*coaster);
        if (section->settings.type == section_type) {
            continue;
        }
        auto settings = record.settings;
        settings.type = section_type;
        settings.apply_type_defaults(section_type);
        section->apply_settings(settings);
        changed = true;
    }
    if (!changed) {
        return false;
    }
    std::uint32_t const changes = section_type_changes;
    coaster->add_changes(changes);
    return true;
}

void SectionTypeChangeCommand::undo(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    for (auto const& record : records) {
        record.section_in(*coaster)->apply_settings(record.settings);
    }
    std::uint32_t const changes = section_type_changes;
    coaster->add_changes(changes);
}
}
