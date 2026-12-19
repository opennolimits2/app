#include "nolimits/coaster.hpp"

#include "nolimits/base_track.hpp"
#include "nolimits/coaster_intern.hpp"
#include "nolimits/final_render_bolt_or_nut.hpp"
#include "nolimits/final_render_static_object.hpp"
#include "nolimits/final_render_support_tube.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/section.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_segmentation.hpp"
#include "nolimits/track_style.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {
void build_support_rail_connector(std::vector<engine::IntrusivePointer<engine::Entity>>& render_entities, engine::JobState* job_state, PathTable* table,
                                  SupportRailConnector* connector, bool applied, NLCoaster* coaster, float value) {
    auto* const supports = coaster->supports.get();
    CoasterStyleSettings style;
    style.assign(coaster->style_settings);
    auto const flags = connector->render_layers();
    TrackPoint const* point = nullptr;
    if (connector->owner_point != nullptr) {
        point = connector->owner_point;
    } else if (connector->prefab_index != -1) {
        auto* const object = supports->generated_rail_connector_object(connector->prefab_index);
        if (object != nullptr) {
            point = static_cast<TrackPoint*>(object)->as_track_point();
        }
    }
    if (point != nullptr && point->base_track != nullptr) {
        auto* const base_track = point->base_track;
        auto const coord = base_track->step_coord_from_vertex_span_position(point->vertex_span_position);
        auto* const segment = base_track->segmentation.segment_at(coord);
        if (segment != nullptr) {
            segment->settings.apply_overrides(&style);
            auto* const track_style = coaster->style->track_style.get();
            track_style->copy_mode_value(&style, segment, true);
        }
    }
    bool unpainted_metal;
    style.support_color = connector->resolved_color(&style, &unpainted_metal);
    SupportNodeMainBeam main_beam;
    if (connector->used_support_node_count >= 1) {
        auto* const rail_node = connector->support_node(0, true);
        main_beam.select_from(rail_node);
    }
    auto* const placement = &connector->placement;
    if (placement->track_index == -1 || static_cast<std::uint32_t>(placement->placement_type) < static_cast<std::uint32_t>(RailConnectorPlacementType::corkscrew_straight_down)) {
        return;
    }
    auto entity = create_rail_support_connector(job_state, table, coaster, &style, placement, &main_beam, &flags, applied, unpainted_metal, value);
    if (entity.get() == nullptr) {
        return;
    }
    append_to_render_entities(render_entities, static_cast<engine::GameObject*>(entity.get()));
}
}
