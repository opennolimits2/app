#include "engine/bitmap_size.hpp"

#include "engine/integer_tools.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/texture_creation.hpp"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <memory>

namespace engine {
bool BitmapSize::storable() const {
    if (width < 0 || height < 0) {
        return false;
    }
    if (width == INT32_MAX || height == INT32_MAX) {
        return false;
    }
    if (!Tools::product_fits_in_32_bits(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height))) {
        return false;
    }
    return static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width) < INT32_MAX;
}

bool BitmapSize::is_valid(bool allow_empty) const {
    if (width < 0 || height < 0) {
        return false;
    }
    if (allow_empty) {
        if (width == INT32_MAX || height == INT32_MAX) {
            return false;
        }
    } else if (width == INT32_MAX || width == 0 || height == 0 || height == INT32_MAX) {
        return false;
    }
    if (!Tools::product_fits_in_32_bits(static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height))) {
        return false;
    }
    return static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width) < INT32_MAX;
}

bool BitmapSize::is_power_of_two() const {
    return std::has_single_bit(static_cast<std::uint32_t>(width)) && std::has_single_bit(static_cast<std::uint32_t>(height));
}

std::unique_ptr<std::uint32_t[]> BitmapSize::allocate_pixels() const {
    if (!storable()) {
        throw_runtime_exception("Invalid bitmap size");
    }
    if (width < 1 || height < 1) {
        return nullptr;
    }
    auto const count = static_cast<std::uint32_t>(height) * static_cast<std::uint32_t>(width);
    return std::make_unique_for_overwrite<std::uint32_t[]>(count);
}
}
