#include "engine/big_endian_buffer.hpp"

#include "engine/byte_order.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace engine {

void BigEndianBuffer::append(std::uint8_t const* data, std::size_t count) {
    if (count == 0) {
        return;
    }
    auto const previous_size = bytes.size();
    bytes.resize(previous_size + count);
    std::copy_n(data, count, bytes.begin() + static_cast<std::ptrdiff_t>(previous_size));
}

void BigEndianBuffer::append_uint16(std::uint32_t value) {
    std::array<std::uint8_t, 2> stored;
    Tools::store_big_endian(static_cast<std::uint16_t>(value), stored.data());
    append(stored.data(), stored.size());
}

void BigEndianBuffer::append_uint32(std::uint32_t value) {
    std::array<std::uint8_t, 4> stored;
    Tools::store_big_endian(value, stored.data());
    append(stored.data(), stored.size());
}

}
