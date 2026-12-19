#pragma once

#include "engine/matrix.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
struct SupportTrackPoint;

struct SupportTrackPoint : TrackPoint {
    SupportTrackPoint(double vertex_span_position, OwnedRailConnector prefab);
    ~SupportTrackPoint() override;
    void set_pick_selected(bool selected, std::uint64_t index) override;
    bool pick_selected(std::uint64_t index) const override;
    std::uint64_t pick_count() const override;
    PickChangeFlags modification_flags() const override;
    Support* pick_at(std::uint64_t index) override;
    SupportTrackPoint* as_support_track_point() override;
    void update_rail_connector(engine::Matrix4x3rm<double> const* frame, BaseTrack* base_track, double const* step_coord) override;

    void replace_rail_connector(OwnedRailConnector& connector);

    OwnedRailConnector rail_connector;
};
}
