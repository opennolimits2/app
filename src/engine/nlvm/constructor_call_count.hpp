#pragma once

#include "engine/nlvm/nlvm_syntax.hpp"

#include <cstdint>

namespace engine::nlvm {
struct ConstructorCallCount {
    std::int32_t this_calls;
    std::int32_t super_calls;

    ConstructorCallCount add_calls(ConstructorCallCount const& second) const;
};
}
