#include "engine/partial_texture.hpp"

#include "engine/gui/gui.hpp"

#include <algorithm>
#include <atomic>
#include <ranges>

namespace engine {
void CountedPartialTextureDeleter::operator()(PartialTexture* texture) const {
    std::atomic_ref{partial_texture_count}.fetch_sub(1, std::memory_order_acq_rel);
    delete texture;
}
}
