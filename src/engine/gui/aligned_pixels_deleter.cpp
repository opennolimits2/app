#include "engine/gui/aligned_pixels_deleter.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/gui/gui_font.hpp"

#include <cstdint>

namespace engine::gui {
void AlignedPixelsDeleter::operator()(std::uint32_t* pixels) const {
    free_aligned_memory(pixels);
}
}
