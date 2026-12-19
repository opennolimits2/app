#pragma once

#include "engine/allege.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::htmlbrowser {

inline std::size_t checked_count(std::vector<std::int32_t> const& values) {
    ASSERT(values.size() < INT32_MAX);
    return values.size();
}

}
