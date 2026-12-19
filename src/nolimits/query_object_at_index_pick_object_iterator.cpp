#include "nolimits/query_object_at_index_pick_object_iterator.hpp"

#include "nolimits/park.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
void QueryObjectAtIndexPickObjectIterator::visit(void* object, std::int64_t at, std::uint64_t) {
    if (index != at) {
        return;
    }
    found = object;
    finished = true;
}
}
