#include "nolimits/commands/atomize_prefabs_command.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/colorable_support_component.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr std::int32_t rail_connector_kind_prefab = 1;
}

AtomizePrefabsCommand::AtomizePrefabsCommand(Park* owner, std::int32_t index) : ParkCommand(owner), coaster_index(index) {
    auto const coaster = park->retain_coaster(index);
    auto const track_count = static_cast<std::int32_t>(coaster->custom_tracks.size());
    if (track_count >= 1) {
        for (std::uint32_t track_index = 0; track_index != static_cast<std::uint32_t>(track_count); ++track_index) {
            auto* const track = coaster->custom_track_at(static_cast<std::int32_t>(track_index));
            auto const point_count = track->support_track_point_count();
            for (std::int32_t point_index = 0; point_index < point_count; ++point_index) {
                auto* const point = track->support_track_point(point_index);
                auto* const connector = point->rail_connector.get();
                if (connector->kind != rail_connector_kind_prefab) {
                    continue;
                }
                if (!point->pick_selected(0)) {
                    continue;
                }
                auto const properties = support_prefab_properties(&connector->flags);
                auto const color = connector->color_index;
                AtomizedPrefab prefab{.track_index = static_cast<std::int32_t>(track_index),
                                      .point_index = point_index,
                                      .path = connector->path(),
                                      .properties = static_cast<std::uint8_t>(properties),
                                      .color = color};
                prefabs.emplace_back(std::move(prefab));
            }
        }
    }
    set_name("Atomize Prefab");
}

AtomizePrefabsCommand::~AtomizePrefabsCommand() = default;

void AtomizePrefabsCommand::undo(engine::JobState*) {
    if (prefabs.empty()) {
        return;
    }
    auto const coaster = park->retain_coaster(coaster_index);
    auto* const supports = coaster->supports.get();
    for (auto count = prefabs.size(); count != 0; --count) {
        auto const& prefab = prefabs[count - 1];
        auto* const track = coaster->custom_track_at(prefab.track_index);
        auto* const connector = track->support_track_point(prefab.point_index)->rail_connector.get();
        while (prefab.beam_count < static_cast<std::int32_t>(supports->beams.size())) {
            supports->delete_beam_at(static_cast<std::int32_t>(supports->beams.size()) - 1);
        }
        while (prefab.free_node_count < static_cast<std::int32_t>(supports->free_nodes.size())) {
            supports->remove_free_node_at(static_cast<std::int32_t>(supports->free_nodes.size()) - 1);
        }
        while (prefab.footer_node_count < static_cast<std::int32_t>(supports->footer_nodes.size())) {
            supports->remove_footer_node_at(static_cast<std::int32_t>(supports->footer_nodes.size()) - 1);
        }
        connector->set_kind(rail_connector_kind_prefab);
        connector->path().assign(prefab.path);
        connector->set_properties(prefab.properties);
        connector->color_index = prefab.color;
    }
    coaster->add_supports_changes();
}
}
