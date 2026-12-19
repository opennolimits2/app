#include "nolimits/support_beam_nodes_pick_object.hpp"

#include "engine/allege.hpp"
#include "engine/angle.hpp"
#include "engine/intersection.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/signed_low_word.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track_point.hpp"

#include <array>
#include <cstdint>

namespace nolimits {
bool SupportBeamNodesPickObject::pick_available(std::uint64_t index) const {
    if (beam == nullptr) {
        return false;
    }
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(beam->beam_nodes.size()))) > index;
}

void SupportBeamNodesPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    if (beam == nullptr) {
        return;
    }
    auto const size = beam->beam_nodes.size();
    if (index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    beam->beam_nodes[at]->selected = selected;
}

bool SupportBeamNodesPickObject::pick_selected(std::uint64_t index) const {
    if (beam == nullptr) {
        return false;
    }
    auto const size = beam->beam_nodes.size();
    if (index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return false;
    }
    auto const at = signed_low_word(index);
    ASSERT_VECTOR_INDEX(static_cast<std::uint64_t>(at), size);
    return beam->beam_nodes[at]->selected;
}

std::uint64_t SupportBeamNodesPickObject::pick_count() const {
    if (beam == nullptr) {
        return 0;
    }
    return static_cast<std::uint64_t>(signed_low_word(beam->beam_nodes.size()));
}

PickChangeFlags SupportBeamNodesPickObject::modification_flags() const {
    return {.flags = 8};
}

bool SupportBeamNodesPickObject::supports_move_type(PickMoveType type, std::uint64_t index) const {
    if (type != PickMoveType::move_along_beam) {
        return false;
    }
    if (beam == nullptr) {
        return false;
    }
    return static_cast<std::uint64_t>(signed_low_word(beam->beam_nodes.size())) > index;
}

Support* SupportBeamNodesPickObject::pick_at(std::uint64_t index) {
    if (beam == nullptr) {
        return nullptr;
    }
    auto const size = beam->beam_nodes.size();
    if (index >= static_cast<std::uint64_t>(signed_low_word(size))) {
        return nullptr;
    }
    auto const signed_index = static_cast<std::int32_t>(index);
    if (signed_index < 0) {
        return nullptr;
    }
    if (static_cast<std::int32_t>(size) <= signed_index) {
        return nullptr;
    }
    auto const at = static_cast<std::uint32_t>(index);
    ASSERT_VECTOR_INDEX(at, size);
    return beam->beam_nodes[at].get();
}
}
