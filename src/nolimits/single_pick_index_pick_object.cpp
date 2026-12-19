#include "nolimits/single_pick_index_pick_object.hpp"

#include "nolimits/coaster.hpp"
#include "nolimits/track_trigger.hpp"

#include <cstdint>

namespace nolimits {
bool SinglePickIndexPickObject::pick_available(std::uint64_t index) const {
    return index == 0;
}

void SinglePickIndexPickObject::set_pick_selected(bool selected, std::uint64_t index) {
    if (index != 0) {
        return;
    }
    this->selected = selected;
}

bool SinglePickIndexPickObject::pick_selected(std::uint64_t index) const {
    if (index != 0) {
        return false;
    }
    return selected;
}

std::uint64_t SinglePickIndexPickObject::pick_count() const {
    return 1;
}
}
