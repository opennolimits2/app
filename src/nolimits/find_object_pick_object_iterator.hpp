#pragma once

#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct FindObjectPickObjectIterator : PickObjectIterator {
    std::int64_t found_index = -1;
    void* target = nullptr;

    void visit(void* object, std::int64_t at, std::uint64_t sub) override;
};
}
