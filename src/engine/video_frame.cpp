#include "engine/ogg_av_stream.hpp"

#include "engine/renderer.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace engine {
void VideoFrame::fill_with_zero(std::uint8_t* data, std::uint64_t size) {
    std::memset(data, 0, size);
}

void VideoFrame::fill_with_chroma_center(std::uint8_t* data, std::uint64_t size) {
    std::memset(data, 0x80, size);
}

VideoFrame* VideoFrame::release() {
    for (auto& plane : planes) {
        plane.clear();
    }
    return this;
}
}
