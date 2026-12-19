#include "nolimits/deselect_pick_object_iterator.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/editor_menu.hpp"
#include "nolimits/pick_change_flags.hpp"
#include "nolimits/pick_object.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_point.hpp"

#include <cstdint>

namespace nolimits {
void DeselectPickObjectIterator::visit(void* visited_object, std::int64_t, std::uint64_t sub) {
    auto* const object = static_cast<PickObject*>(visited_object);
    auto const index = static_cast<std::int64_t>(sub);
    if ((object->modification_flags().flags & mask) == 0) {
        return;
    }
    if (object->pick_selected(index) == 0) {
        return;
    }
    object->set_pick_selected(false, index);
    changed = 1;
}
}
