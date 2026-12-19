#pragma once

#include "engine/vector.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct AveragePositionSelectedPickObjectIterator : PickObjectIterator {
    std::uint64_t count = 0;
    engine::Vector3<double> position;

    void visit(void* visited_object, std::int64_t unused_index, std::uint64_t sub) override;
    void finish();
};
}
