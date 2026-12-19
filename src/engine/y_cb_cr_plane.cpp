#include "engine/y_cb_cr_plane.hpp"

#include "engine/ogg_av_stream.hpp"
#include "engine/renderer.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine {
std::uint64_t YCbCrPlane::area() const {
    return static_cast<std::uint64_t>(static_cast<std::int64_t>(height) * static_cast<std::int64_t>(width));
}

void YCbCrPlane::copy_rows(VideoPlane const& target, bool flip, std::int32_t start, std::int32_t end) const {
    auto const rows = end - start;
    auto target_stride = target.width;
    std::int32_t offset = 0;
    if (flip) {
        offset = (height + ~start) * target_stride;
        target_stride = -target_stride;
    } else {
        offset = target_stride * start;
    }
    if (rows < 1) {
        return;
    }
    auto const* from = data + static_cast<std::int64_t>(stride) * start;
    auto* to = target.data + offset;
    for (auto remaining = rows; remaining > 0; --remaining) {
        std::memcpy(to, from, static_cast<std::size_t>(width));
        from += stride;
        to += target_stride;
    }
}
}
