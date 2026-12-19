#include "nolimits/find_object_pick_object_iterator.hpp"

#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
void FindObjectPickObjectIterator::visit(void* object, std::int64_t at, std::uint64_t) {
    if (target != object) {
        return;
    }
    found_index = at;
    finished = true;
}
}
