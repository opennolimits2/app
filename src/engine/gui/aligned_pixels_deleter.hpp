#pragma once

#include "engine/vector.hpp"

#include <cstdint>

namespace engine::gui {
struct AlignedPixelsDeleter {
    void operator()(std::uint32_t* pixels) const;
};
}
