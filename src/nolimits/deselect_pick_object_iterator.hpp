#pragma once

#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct DeselectPickObjectIterator : PickObjectIterator {
    std::uint32_t mask = 0;
    bool changed = false;

    void visit(void* object, std::int64_t at, std::uint64_t sub) override;
};
}
