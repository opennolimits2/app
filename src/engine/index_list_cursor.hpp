#pragma once

#include <cstdint>

namespace engine {
struct IndexListCursor {
    std::uint64_t consumed = 0;
    std::uint64_t list_start = 0;
    std::uint64_t list_index = 0;
};
}
