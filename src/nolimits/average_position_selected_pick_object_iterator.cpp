#include "nolimits/average_position_selected_pick_object_iterator.hpp"

#include "nolimits/pick_object.hpp"

#include <cstdint>

namespace nolimits {
void AveragePositionSelectedPickObjectIterator::visit(void* visited_object, std::int64_t, std::uint64_t sub) {
    auto* const visited = static_cast<PickObject*>(visited_object);
    if (!visited->pick_selected(sub)) {
        return;
    }
    ++count;
    auto const picked = visited->pick_position(sub);
    position.x += static_cast<double>(picked.x);
    position.y += static_cast<double>(picked.y);
    position.z += static_cast<double>(picked.z);
}

void AveragePositionSelectedPickObjectIterator::finish() {
    if (count == 0) {
        return;
    }
    auto const divisor = static_cast<double>(count);
    position.x /= divisor;
    position.y /= divisor;
    position.z /= divisor;
}
}
