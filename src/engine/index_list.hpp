#pragma once

#include <cstdint>

namespace engine {

struct IndexList {
    std::uint16_t const* indices = nullptr;
    std::uint32_t count = 0;
};

}
