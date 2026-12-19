#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine {

struct BigEndianBuffer {
    std::vector<std::uint8_t> bytes;

    void append(std::uint8_t const* data, std::size_t count);
    void append_uint16(std::uint32_t value);
    void append_uint32(std::uint32_t value);
};

}
