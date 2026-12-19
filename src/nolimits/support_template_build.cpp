#include "nolimits/support_template.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace nolimits {

template <typename Element>
Element const& Supports::unsigned_checked_element(std::vector<Element> const& elements, std::uint64_t index) {
    ASSERT_VECTOR_INDEX(index, elements.size());
    return elements[index];
}

void Supports::collect_selected_nodes(std::vector<Support*>& selected) {
    auto const free_node_count = static_cast<std::int32_t>(free_nodes.size());
    if (free_node_count >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(free_node_count); ++index) {
            auto* const node = unsigned_checked_element(free_nodes, index).get();
            if (node->selected) {
                selected.push_back(node);
            }
        }
    }
    auto const footer_node_count = static_cast<std::int32_t>(footer_nodes.size());
    if (footer_node_count >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(footer_node_count); ++index) {
            auto* const node = unsigned_checked_element(footer_nodes, index).get();
            if (node->selected) {
                selected.push_back(node);
            }
        }
    }
    auto const beam_count = static_cast<std::int32_t>(beams.size());
    if (beam_count >= 1) {
        for (std::uint64_t index = 0; index != static_cast<std::uint32_t>(beam_count); ++index) {
            auto* const beam = unsigned_checked_element(beams, index).get();
            if (beam->selected) {
                selected.push_back(beam);
            }
        }
    }
}

}
