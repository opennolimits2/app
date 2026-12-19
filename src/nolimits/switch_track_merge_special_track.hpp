#pragma once

#include "engine/intrusive_pointer.hpp"
#include "nolimits/device.hpp"
#include "nolimits/special_track.hpp"
#include "nolimits/switch_track_special_track.hpp"
#include "nolimits/track_style.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>
#include <memory>

namespace nolimits {
struct BlockNode;
struct SwitchTrackSpecialTrack;
struct SwitchTrackMergeSpecialTrack;

struct SwitchTrackMergeSpecialTrack : SwitchTrackSpecialTrack {
    explicit SwitchTrackMergeSpecialTrack(char const* name);
    SpecialTrackType special_track_type() const override;
    bool resize_connections(std::int32_t socket_count, std::int32_t plug_count) override;
    std::unique_ptr<BlockNode> block_node(bool scripted) override;
    SwitchTrackMergeSpecialTrack const* as_merge_special_track() const override;
    void apply_state() override;
    void refresh_for_style(CoasterStyle const* style) override;
    bool is_exit_connection_track(Track const* track) const override;
    bool is_entry_connection_track(Track const* track) const override;
};
}
