#include "nolimits/supports.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/section.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/terrain.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_segmentation.hpp"

namespace nolimits {
Segment* SupportRailNode::owner_segment() const {
    auto const* const connector = owner_rail_connector;
    if (connector == nullptr) {
        return nullptr;
    }
    auto* const owner_point = connector->owner_point;
    if (owner_point != nullptr) {
        auto* const base_track = owner_point->base_track;
        if (base_track == nullptr) {
            return nullptr;
        }
        auto const coord = base_track->step_coord_from_vertex_span_position(owner_point->vertex_span_position);
        return base_track->segmentation.segment_at(coord);
    }
    auto const* const owner_track = connector->owner_track;
    if (owner_track == nullptr) {
        return nullptr;
    }
    return owner_track->segmentation.segment_at(StepCoord{.value = connector->track_position});
}

engine::Vector3<float> SupportRailNode::position(SupportBeamFrames*) const {
    return rail_position;
}

void SupportRailNode::set_positions(engine::Vector3<float> const* rail, engine::Vector3<float> const* secondary, bool ignores_rail_direction, bool has_support_line) {
    rail_position = *rail;
    secondary_position = *secondary;
    this->ignores_rail_direction = ignores_rail_direction;
    this->has_support_line = has_support_line;
}

void SupportRailNode::set_positions_from_doubles(engine::Vector3<double> const* rail, engine::Vector3<double> const* secondary, bool ignores_rail_direction,
                                                   bool has_support_line) {
    rail_position = {static_cast<float>(rail->x), static_cast<float>(rail->y), static_cast<float>(rail->z)};
    secondary_position = {static_cast<float>(secondary->x), static_cast<float>(secondary->y), static_cast<float>(secondary->z)};
    this->ignores_rail_direction = ignores_rail_direction;
    this->has_support_line = has_support_line;
}

void SupportRailNode::set_positions_from_double_secondary(engine::Vector3<float> const* rail, engine::Vector3<double> const* secondary,
                                                            bool ignores_rail_direction, bool has_support_line) {
    rail_position = *rail;
    secondary_position = {static_cast<float>(secondary->x), static_cast<float>(secondary->y), static_cast<float>(secondary->z)};
    this->ignores_rail_direction = ignores_rail_direction;
    this->has_support_line = has_support_line;
}

void SupportRailNode::set_positions_from_double_rail(engine::Vector3<double> const* rail, engine::Vector3<float> const* secondary, bool ignores_rail_direction,
                                                      bool has_support_line) {
    rail_position = {static_cast<float>(rail->x), static_cast<float>(rail->y), static_cast<float>(rail->z)};
    secondary_position = *secondary;
    this->ignores_rail_direction = ignores_rail_direction;
    this->has_support_line = has_support_line;
}

SupportRailNode const* SupportRailNode::query_as_rail_node() const {
    return this;
}

SelectableSupportComponent const* SupportRailNode::query_selectable_component() const {
    if (owner_rail_connector == nullptr) {
        return nullptr;
    }
    return owner_rail_connector;
}

ColorableSupportComponent const* SupportRailNode::query_colorable_component() const {
    if (owner_rail_connector == nullptr) {
        return nullptr;
    }
    return owner_rail_connector;
}
}
