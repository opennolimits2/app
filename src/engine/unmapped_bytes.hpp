#pragma once

#include <array>
#include <cstddef>

namespace engine {

template <std::size_t count>
struct UnmappedBytes {
    std::array<std::byte, count> bytes;

    UnmappedBytes() {
    }

    UnmappedBytes(UnmappedBytes const&) {
    }

    UnmappedBytes& operator=(UnmappedBytes const&) {
        return *this;
    }
};

}
