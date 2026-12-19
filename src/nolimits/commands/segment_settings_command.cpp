#include "nolimits/commands/segment_settings_command.hpp"

#include "engine/job_state.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/coaster_commands.hpp"
#include "nolimits/coaster_style.hpp"
#include "nolimits/editor_command_actions.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/segment_settings_dialog.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_tunnel.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace nolimits {
namespace {
constexpr std::uint32_t SEGMENT_CHANGES = 0x100;
}

SegmentSettingsCommand::~SegmentSettingsCommand() = default;

void SegmentSettingsCommand::undo(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    for (auto const& record : previous_settings) {
        auto const& segments = coaster->track_at(record.track_index).segmentation()->segments;
        segments[static_cast<std::size_t>(static_cast<std::int64_t>(record.segment_index))]->settings = record.settings;
    }
    coaster->add_changes(SEGMENT_CHANGES);
}

namespace {
constexpr std::uint32_t SPINE_SLOT_COUNT = 8;
}

SegmentSettingsCommand::SegmentSettingsCommand(Park* owner, std::int32_t index) : ParkCommand(owner), coaster_index(index) {
    set_name("Segment Settings");
}

bool SegmentSettingsCommand::execute(engine::JobState*) {
    auto coaster_reference = park->retain_coaster(coaster_index);
    auto* const coaster = coaster_reference.get();
    if (first_execution) {
        first_execution = false;
        auto* const track_style = coaster->style->track_style.get();
        std::array<bool, SPINE_SLOT_COUNT> common_slots;
        common_slots.fill(true);
        auto const track_count = static_cast<std::int32_t>(coaster->tracks.size());
        for (std::uint32_t track_index = 0; track_count >= 1 && track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
            auto const& segments = coaster->checked_track(track_index).segmentation()->segments;
            auto const segment_count = static_cast<std::int32_t>(segments.size());
            for (std::uint32_t segment_index = 0; segment_count >= 1 && segment_index != static_cast<std::uint32_t>(segment_count); ++segment_index) {
                auto* const segment = segments[segment_index];
                if (segment == nullptr) {
                    continue;
                }
                if (!segment->selected) {
                    continue;
                }
                std::array<bool, SPINE_SLOT_COUNT> used_slots{};
                for (std::uint32_t requested = 0; requested != SPINE_SLOT_COUNT; ++requested) {
                    auto const slot = track_style->plain_track_slot(segment, static_cast<std::int32_t>(requested));
                    if (static_cast<std::uint32_t>(slot) <= SPINE_SLOT_COUNT - 1) {
                        used_slots[static_cast<std::uint32_t>(slot)] = true;
                    }
                }
                auto const surroundings = segment_tunnel_surroundings(segment);
                auto const mapped_slot = track_style->mapped_slot(segment);
                for (std::uint32_t slot = 0; slot != SPINE_SLOT_COUNT; ++slot) {
                    common_slots[slot] = common_slots[slot] && used_slots[slot];
                }
                previous_settings.emplace_back(SegmentSettingsRecord{
                    .track_index = static_cast<std::int32_t>(track_index),
                    .segment_index = static_cast<std::int32_t>(segment_index),
                    .settings = segment->settings,
                    .style_slot = mapped_slot,
                    .tunnel_surroundings = surroundings,
                });
            }
        }
        if (!previous_settings.empty()) {
            auto const& core = track_style->core;
            std::array<char const*, SPINE_SLOT_COUNT> names{};
            std::uint32_t named_count = 0;
            for (std::uint32_t slot = 0; slot != SPINE_SLOT_COUNT; ++slot) {
                if (common_slots[slot]) {
                    auto const* const spine_type = core.enabled_spine_type(slot);
                    if (spine_type != nullptr && !spine_type->name.text.empty()) {
                        names[slot] = spine_type->name.text.c_str();
                    }
                }
                if (names[slot] != nullptr) {
                    ++named_count;
                }
            }
            if (named_count == 0) {
                names[0] = "Standard";
            } else if (named_count == 1) {
                for (auto& name : names) {
                    if (name != nullptr) {
                        name = "Standard";
                        break;
                    }
                }
            } else {
                mixed_styles = true;
            }
            auto* const created = new SegmentSettingsDialog(previous_settings.front().tunnel_surroundings);
            engine::IntrusivePointer<SegmentSettingsDialog> const dialog{created};
            coaster->refresh_support_option_flags();
            auto const* const first_record = previous_settings.data();
            created->support_options = &coaster->supports->options;
            auto const& coaster_style_settings = coaster->style_settings;
            created->default_main_color = coaster_style_settings.main_color;
            created->default_tie_color = coaster_style_settings.tie_color;
            created->default_rail_color = coaster_style_settings.rail_color;
            created->default_handrails_color = coaster_style_settings.handrails_color;
            created->default_catwalk_color = coaster_style_settings.catwalk_color;
            created->default_spine_color_scheme = static_cast<std::int32_t>(coaster_style_settings.spine_color_scheme);
            created->spine_type_names = names;
            for (std::uint32_t slot = 0; slot != SPINE_SLOT_COUNT; ++slot) {
                created->spine_color_scheme_names[slot] = core.spine_color_scheme_name(slot);
            }
            created->settings = first_record->settings;
            created->settings.style_slot = first_record->style_slot;
            created->set_view_enabled("tunnel.combobox", true);
            created->set_view_enabled("tunnel.label", true);
            created->set_view_enabled("spinetype.combobox", mixed_styles);
            created->set_view_enabled("spinetype.label", mixed_styles);
            if (created->run_modal() == engine::gui::DialogResult::accepted) {
                for (auto const& record : previous_settings) {
                    auto const style_slot = mixed_styles ? created->settings.style_slot : record.settings.style_slot;
                    SegmentSettingsRecord applied{
                        .track_index = record.track_index,
                        .segment_index = record.segment_index,
                        .settings = created->settings,
                        .style_slot = style_slot,
                        .tunnel_surroundings = record.tunnel_surroundings,
                    };
                    applied.settings.style_slot = style_slot;
                    applied_settings.emplace_back(applied);
                }
            }
        }
    }
    if (!applied_settings.empty()) {
        for (auto const& record : applied_settings) {
            auto const& segments = coaster->checked_track(static_cast<std::uint64_t>(static_cast<std::int64_t>(record.track_index))).segmentation()->segments;
            segments[static_cast<std::size_t>(static_cast<std::int64_t>(record.segment_index))]->settings = record.settings;
        }
        std::uint32_t const changes = 0x100;
        coaster->add_changes(changes);
    }
    coaster_reference.reset();
    return !applied_settings.empty();
}
}
