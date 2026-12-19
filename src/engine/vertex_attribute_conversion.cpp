#include "engine/vertex_buffer.hpp"

#include <cstdint>

namespace engine {

namespace {

constexpr float BYTE_SCALE = 255.0f;

}

void pack_normalized_bytes(std::int32_t count, float const* source, std::uint8_t* destination) {
    for (std::int32_t index = 0; index < count; ++index) {
        auto const value = source[index];
        if (value >= 1.0f) {
            destination[index] = 0xff;
        } else if (value > 0.0f) {
            destination[index] = static_cast<std::uint8_t>(static_cast<std::int32_t>(value * BYTE_SCALE));
        } else {
            destination[index] = 0;
        }
    }
}

void unpack_normalized_bytes(std::int32_t count, std::uint8_t const* source, float* destination) {
    for (std::int32_t index = 0; index < count; ++index) {
        destination[index] = static_cast<float>(source[index]) / BYTE_SCALE;
    }
}

}
