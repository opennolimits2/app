#pragma once

#include "nolimits/editor.hpp"
#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>

namespace nolimits {
struct CountSelectedPickObjectIterator : PickObjectIterator {
    std::uint64_t selected_count = 0;
    std::uint64_t support_count = 0;
    std::uint64_t prefab_count = 0;
    std::uint64_t beam_node_count = 0;

    void visit(void* object, std::int64_t at, std::uint64_t sub) override;
};
}
