#pragma once

#include "nolimits/pick_object_iterator.hpp"

#include <cstdint>
#include <functional>

namespace nolimits {

using PickObjectCallback = std::function<bool(void*, std::int64_t, std::uint64_t)>;

struct LambdaPickObjectIterator : PickObjectIterator {
    PickObjectCallback* callback = nullptr;

    void visit(void* object, std::int64_t index, std::uint64_t sub_index) override;
};

}
