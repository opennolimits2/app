#include "engine/vertex_format.hpp"

#include <array>
#include <cstdint>

namespace engine {
namespace {
constexpr std::array<std::uint64_t, 5> ARRAY_FORMAT_SIZES = {4, 8, 12, 16, 4};
}

std::uint64_t VertexFormat::vertex_size() const {
    std::uint64_t total = 0;
    for (auto const format : array_formats) {
        auto const index = static_cast<std::uint32_t>(format) - 1;
        if (index <= 4) {
            total += ARRAY_FORMAT_SIZES[index];
        }
    }
    return total;
}

std::uint32_t VertexFormat::array_offset(std::uint32_t array) const {
    std::uint64_t total = 0;
    for (std::uint32_t index = 0; index < array; ++index) {
        auto const format_index = static_cast<std::uint32_t>(array_formats[index]) - 1;
        if (format_index <= 4) {
            total += ARRAY_FORMAT_SIZES[format_index];
        }
    }
    return static_cast<std::uint32_t>(total);
}

bool VertexFormat::equals(VertexFormat const& other) const {
    if (&other == this) {
        return true;
    }
    return array_formats == other.array_formats && position_array == other.position_array && normal_array == other.normal_array &&
           skinning_weights_array == other.skinning_weights_array;
}
}
