#pragma once

#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/option_names.hpp"
#include "nolimits/section_devices.hpp"
#include "nolimits/track_attachment.hpp"
#include "nolimits/track_end_connection.hpp"
#include "nolimits/track_end_extents.hpp"
#include "nolimits/track_slot_build.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>

namespace nolimits {
struct SwitchTrackSpecialTrack;
struct TrackStyle;

enum class TubeFlag;

struct TrackSegmentBuildContext {
    OptionNames const* options = nullptr;
    TrackAttachmentCollection const* attachments = nullptr;
    CoasterStyleSettings style_settings;
    std::shared_ptr<TrackStyle> track_style;
    std::int32_t point_count;
    bool open_start;
    bool open_end;
    TrackEndExtents end_extents;
    double start_skew;
    double end_skew;
    std::int32_t previous_slot;
    std::int32_t current_slot;
    std::int32_t next_slot;
    SectionDevices previous_section_devices;
    SectionDevices section_devices;
    bool chain_lift;
    bool anti_rollback;
    SectionDevices next_section_devices;
    TrackEndConnection previous_connection;
    TrackEndConnection next_connection;

    TrackSegmentBuildContext(OptionNames const* new_options, TrackAttachmentCollection const* new_attachments,
                             std::shared_ptr<TrackStyle> const& new_track_style)
        : options(new_options), attachments(new_attachments), track_style(new_track_style) {
        point_count = 0;
        open_start = false;
        open_end = false;
        end_extents = {};
        start_skew = 0;
        end_skew = 0;
        previous_slot = 0;
        current_slot = 0;
        next_slot = 0;
        previous_section_devices = {};
        section_devices = {};
        chain_lift = false;
        anti_rollback = false;
        next_section_devices = {};
    }

    TrackSegmentBuildContext(TrackSegmentBuildContext const& source) = default;
    TrackSegmentBuildContext& operator=(TrackSegmentBuildContext const&) = delete;

    CoasterStyleSettings& settings() {
        return style_settings;
    }

    CoasterStyleSettings const& settings() const {
        return style_settings;
    }

    SwitchTrackSpecialTrack const* previous_switch_track() const;
    SwitchTrackSpecialTrack const* next_switch_track() const;
    void const* previous_special_track_virtual_11() const;
    void const* next_special_track_virtual_11() const;
    TubeFlag end_flags() const;
};
}
