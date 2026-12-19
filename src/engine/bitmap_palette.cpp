#include "engine/bitmap.hpp"

#include "engine/color.hpp"
#include "engine/image_formats.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/texture_creation.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
std::size_t BitmapPalette::size() const {
    return entries.size();
}

bool BitmapPalette::is_valid_index(std::uint32_t index) const {
    return index < entries.size();
}

std::uint32_t BitmapPalette::color(std::uint32_t index) const {
    return entries[index].color;
}

void BitmapPalette::resize(std::uint32_t count) {
    entries.resize(count);
}

void BitmapPalette::set_entry(std::uint32_t index, std::uint32_t color, std::uint64_t value) {
    if (index >= entries.size()) {
        throw_runtime_exception("invalid palette index");
    }
    entries[index].color = color;
    entries[index].value = value;
}
}
