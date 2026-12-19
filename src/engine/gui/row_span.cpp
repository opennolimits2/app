#include "engine/gui/row_span.hpp"

#include "engine/gui/gui.hpp"
#include "engine/vector.hpp"

#include <cstdint>

namespace engine::gui {
void RowSpan::widen(std::int32_t x) {
    if (x < left) {
        left = x;
    }
    if (x > right) {
        right = x;
    }
}
}
