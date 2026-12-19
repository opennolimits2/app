#include "nolimits/commands/atomize_prefabs_command.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/custom_track.hpp"
#include "nolimits/park.hpp"
#include "nolimits/prefab_support_component.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/support_track_point.hpp"
#include "nolimits/supports.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace nolimits {

template <typename Node>
Node* AtomizePrefabsCommand::checked_node(std::vector<std::unique_ptr<Node>> const& nodes, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, nodes.size());
    return nodes[index].get();
}

bool AtomizePrefabsCommand::execute(engine::JobState*) {
    auto const coaster = park->retain_coaster(coaster_index);
    auto const first = first_execution;
    if (first) {
        first_execution = false;
    }
    auto const begin = prefabs.begin();
    auto const end = prefabs.end();
    if (begin == end) {
        return false;
    }
    auto* const supports = coaster->supports.get();
    for (auto prefab = begin; prefab != end; ++prefab) {
        auto* const track = coaster->custom_track_at(prefab->track_index);
        auto* const point = track->support_track_point(prefab->point_index);
        auto const generated_index = supports->generated_object_index(point);
        prefab->footer_node_count = static_cast<std::int32_t>(supports->footer_nodes.size());
        prefab->beam_count = static_cast<std::int32_t>(supports->beams.size());
        prefab->free_node_count = static_cast<std::int32_t>(supports->free_nodes.size());
        OwnedRailConnector found;
        for (std::size_t index = 0; index < supports->attachments.size();) {
            if (supports->attachments[index]->prefab_index != generated_index) {
                ++index;
                continue;
            }
            if (found != nullptr) {
                engine::Tools::intern_error("More than one prefab RASC detected");
            }
            found = supports->take_attachment(index);
        }
        for (std::size_t index = 0; index < supports->generated_footer_nodes.size();) {
            if (supports->generated_footer_nodes[index]->prefab_index != generated_index) {
                ++index;
                continue;
            }
            auto const footer_count = supports->footer_nodes.size();
            auto owned = supports->take_generated_footer_node(index);
            supports->insert_owned_footer_node(static_cast<std::int32_t>(footer_count), owned);
            if (first) {
                checked_node(supports->footer_nodes, static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(footer_count))))->selected = true;
            }
        }
        for (std::size_t index = 0; index < supports->generated_beams.size();) {
            if (supports->generated_beams[index]->prefab_index != generated_index) {
                ++index;
                continue;
            }
            auto const beam_count = supports->beams.size();
            auto owned = supports->take_generated_beam(index);
            supports->insert_owned_beam(static_cast<std::int32_t>(beam_count), owned);
            if (first) {
                auto* const beam =
                    checked_node(supports->beams, static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(beam_count))));
                beam->selected = true;
                auto const node_count = static_cast<std::int32_t>(beam->beam_nodes.size());
                for (std::int32_t node_index = 0; node_index < node_count; ++node_index) {
                    auto const position = static_cast<std::size_t>(node_index);
                    ASSERT_VECTOR_INDEX(position, beam->beam_nodes.size());
                    beam->beam_nodes[position]->selected = true;
                }
            }
        }
        for (std::size_t index = 0; index < supports->generated_free_nodes.size();) {
            if (supports->generated_free_nodes[index]->prefab_index != generated_index) {
                ++index;
                continue;
            }
            auto const free_count = supports->free_nodes.size();
            auto owned = supports->take_generated_free_node(index);
            supports->insert_owned_free_node(static_cast<std::int32_t>(free_count), owned);
            if (first) {
                checked_node(supports->free_nodes, static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(free_count))))->selected = true;
            }
        }
        if (found == nullptr) {
            continue;
        }
        point->replace_rail_connector(found);
        if (first) {
            point->set_pick_selected(true, 0);
        }
    }
    coaster->add_supports_changes();
    return begin != end;
}

}
