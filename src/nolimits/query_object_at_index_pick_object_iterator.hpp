#pragma once

#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct QueryObjectAtIndexPickObjectIterator : PickObjectIterator {
    std::int64_t index = 0;
    void* found = nullptr;

    void visit(void* object, std::int64_t at, std::uint64_t sub) override;
};
}
