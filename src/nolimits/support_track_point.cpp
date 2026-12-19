#include "nolimits/support_track_point.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/rail_connector_path_models.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_trigger.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>

namespace nolimits {
SupportTrackPoint::SupportTrackPoint(double vertex_span_position, OwnedRailConnector prefab)
    : TrackPoint(vertex_span_position, false), rail_connector(std::move(prefab)) {
    ASSERT(rail_connector != nullptr);
    rail_connector->set_owner_point(this);
}

std::uint64_t SupportTrackPoint::pick_count() const {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(rail_connector->used_support_node_count)) + 1;
}

void SupportTrackPoint::set_pick_selected(bool selected, std::uint64_t) {
    rail_connector->selected = selected;
}

bool SupportTrackPoint::pick_selected(std::uint64_t index) const {
    if (index != 0) {
        return false;
    }
    return rail_connector->selected;
}

PickChangeFlags SupportTrackPoint::modification_flags() const {
    return {.flags = 8};
}

Support* SupportTrackPoint::pick_at(std::uint64_t index) {
    if (index == 0) {
        return rail_connector.get();
    }
    auto const at = index - 1;
    ASSERT(at < static_cast<std::uint64_t>(signed_low_word(rail_connector->used_support_node_count)));
    return rail_connector->support_node(static_cast<std::int32_t>(at), true);
}

void SupportTrackPoint::update_rail_connector(engine::Matrix4x3rm<double> const* frame, BaseTrack* base_track, double const* step_coord) {
    auto* const track = this->base_track;
    if (track == nullptr) {
        return;
    }
    auto const* const coaster = track->coaster();
    if (coaster == nullptr) {
        return;
    }
    rail_connector->update_placement(coaster, frame, base_track, step_coord);
}

void SupportTrackPoint::replace_rail_connector(OwnedRailConnector& connector) {
    if (connector == nullptr) {
        engine::Tools::intern_error("null RASC object");
    }
    if (connector == rail_connector) {
        return;
    }
    if (rail_connector != nullptr) {
        rail_connector->set_owner_point(nullptr);
    }
    rail_connector = std::move(connector);
    rail_connector->set_owner_point(this);
    rail_connector->clear_prefab_index();
}

SupportTrackPoint::~SupportTrackPoint() {
    rail_connector->set_owner_point(nullptr);
}

SupportTrackPoint* SupportTrackPoint::as_support_track_point() {
    return this;
}
}
