#include "nolimits/count_selected_pick_object_iterator.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/support.hpp"
#include "nolimits/support_rail_connector.hpp"
#include "nolimits/supports.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::int32_t prefab_kind = 1;
}

void CountSelectedPickObjectIterator::visit(void* object, std::int64_t, std::uint64_t sub) {
    auto* const visited = static_cast<PickObject*>(object);
    if (!visited->pick_selected(sub)) {
        return;
    }
    ++selected_count;
    auto* const pick = visited->pick_at(sub);
    if (pick == nullptr) {
        return;
    }
    auto const* const connector = pick->query_as_rail_connector();
    if (connector != nullptr && connector->kind == prefab_kind) {
        ++prefab_count;
    } else {
        ++support_count;
    }
    auto const* const node = pick->query_as_node();
    if (node == nullptr) {
        return;
    }
    if (node->query_as_beam_node() != nullptr) {
        ++beam_node_count;
    }
}
}
