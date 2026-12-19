#include "nolimits/query_single_selected_pick_object_iterator.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
void QuerySingleSelectedPickObjectIterator::visit(void* visited_object, std::int64_t, std::uint64_t sub) {
    auto* const visited = static_cast<PickObject*>(visited_object);
    if (!visited->pick_selected(sub)) {
        return;
    }
    if (object != nullptr) {
        object = nullptr;
        several = true;
        return;
    }
    if (several != 0) {
        return;
    }
    object = visited_object;
    index = static_cast<std::int64_t>(sub);
}
}
