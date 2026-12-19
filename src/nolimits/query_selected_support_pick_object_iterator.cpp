#include "nolimits/query_selected_support_pick_object_iterator.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/selectable_support_component.hpp"
#include "nolimits/support.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
bool QuerySelectedSupportPickObjectIterator::scene_objects_enabled() const {
    return false;
}

bool QuerySelectedSupportPickObjectIterator::numbering_enabled() const {
    return false;
}

NLCoaster* QuerySelectedSupportPickObjectIterator::restricted_coaster() const {
    return coaster;
}

void QuerySelectedSupportPickObjectIterator::visit(void* visited_object, std::int64_t, std::uint64_t sub) {
    auto* const pick = static_cast<PickObject*>(visited_object)->pick_at(sub);
    if (pick == nullptr || several != 0) {
        return;
    }
    auto const* const component = pick->query_selectable_component();
    if (!component->selected) {
        return;
    }
    auto* const identity = const_cast<Support*>(component->as_support());
    if (object == nullptr) {
        object = identity;
        return;
    }
    if (identity == object) {
        return;
    }
    object = nullptr;
    several = true;
    finished = true;
}
}
