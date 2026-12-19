#pragma once

#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct QuerySingleSelectedPickObjectIterator : PickObjectIterator {
    void* object = nullptr;
    std::int64_t index = -1;
    bool several = false;

    void visit(void* visited_object, std::int64_t unused_index, std::uint64_t sub) override;
};
}
