#include "nolimits/prefab_support_component.hpp"

#include "engine/allege.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/supports_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

namespace nolimits {
namespace {
constexpr auto marked_for_removal_flag = static_cast<SupportFlag>(0x40000000);

void detach_beam_from_owner(SupportBeam& beam) {
    auto* const owner = beam.owner_supports;
    if (owner == nullptr) {
        return;
    }
    if (beam.pick_object != nullptr) {
        erase_pick_object(owner->pick_objects, beam.pick_object.get());
    }
    beam.owner_supports = nullptr;
}

}

template <typename Node>
void Supports::remove_marked_nodes(std::vector<std::unique_ptr<Node>>& nodes) {
    auto const count = nodes.size();
    if (count == 0) {
        return;
    }
    for (auto position = static_cast<std::int64_t>(count) - 1; position != -1; --position) {
        if (!has_flag(nodes[position]->flags, marked_for_removal_flag)) {
            continue;
        }
        auto const index = static_cast<std::int64_t>(static_cast<std::int32_t>(position));
        ASSERT_VECTOR_INDEX(static_cast<std::size_t>(index), nodes.size());
        auto removed = std::move(nodes[index]);
        removed->owner_supports = nullptr;
        nodes.erase(nodes.begin() + index);
        add_coaster_supports_changes();
    }
}

namespace {

void detach_and_clear(std::vector<std::unique_ptr<SupportBeam>>& beams) {
    for (auto position = beams.rbegin(); position != beams.rend(); ++position) {
        auto& beam = *position;
        detach_beam_from_owner(*beam);
        beam->cache_next_attached_beam_at_start_node = nullptr;
        beam->cache_next_attached_beam_at_end_node = nullptr;
        beam.reset();
    }
    beams.clear();
}
}

OwnedSupportBeam Supports::remove_beam_at(std::int32_t index) {
    auto const position = static_cast<std::size_t>(static_cast<std::int64_t>(index));
    auto const count = beams.size();
    ASSERT_VECTOR_INDEX(position, count);
    auto beam = std::move(beams[position]);
    detach_beam_from_owner(*beam);
    beams.erase(beams.begin() + position);
    add_coaster_supports_changes();
    return beam;
}

void Supports::remove_marked_supports() {
    remove_marked_nodes(free_nodes);
    remove_marked_nodes(footer_nodes);
    for (auto count = beams.size(); count != 0; --count) {
        if (!has_flag(beams[count - 1]->flags, marked_for_removal_flag)) {
            continue;
        }
        remove_beam_at(static_cast<std::int32_t>(count - 1));
    }
}

SupportsBuffer::~SupportsBuffer() {
    detach_and_clear(original_beams);
}

template <typename Support>
void Supports::remove_taken(std::vector<Support>& supports, std::size_t index) {
    supports.erase(supports.begin() + index);
}

template <typename Support>
std::unique_ptr<Support> Supports::checked_take(std::vector<std::unique_ptr<Support>>& supports, std::size_t index) {
    ASSERT_VECTOR_INDEX(index, supports.size());
    return std::move(supports[index]);
}

OwnedRailConnector Supports::take_attachment(std::size_t index) {
    auto connector = checked_take(attachments, index);
    connector->clear_prefab_index();
    connector->owner_track = nullptr;
    connector->track_position = 0;
    remove_taken(attachments, index);
    return connector;
}

OwnedFooterNode Supports::take_generated_footer_node(std::size_t index) {
    auto node = checked_take(generated_footer_nodes, index);
    node->clear_prefab_index();
    node->owner_supports = nullptr;
    remove_taken(generated_footer_nodes, index);
    return node;
}

OwnedSupportBeam Supports::take_generated_beam(std::size_t index) {
    auto beam = checked_take(generated_beams, index);
    beam->clear_prefab_index();
    detach_beam_from_owner(*beam);
    remove_taken(generated_beams, index);
    return beam;
}

OwnedFreeNode Supports::take_generated_free_node(std::size_t index) {
    auto node = checked_take(generated_free_nodes, index);
    node->clear_prefab_index();
    node->owner_supports = nullptr;
    remove_taken(generated_free_nodes, index);
    return node;
}

}
