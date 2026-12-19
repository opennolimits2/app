#include "nolimits/element_frame.hpp"

#include "engine/vector.hpp"
#include "nolimits/park_read_chunks.hpp"

#include <array>

namespace nolimits {
engine::Vector3<double> ElementFrame::position() const {
    return {.x = frame.rows[0][3], .y = frame.rows[1][3], .z = frame.rows[2][3]};
}
}
