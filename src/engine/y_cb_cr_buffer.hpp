#pragma once

#include "engine/av_stream.hpp"
#include "engine/semaphore.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <array>
#include <cstdint>

namespace engine {
struct VideoFrame;

struct YCbCrBuffer {
    std::array<YCbCrPlane, 3> planes;

    void copy_three_planes(bool flip, VideoFrame& frame, std::int32_t luma_start, std::int32_t luma_end, std::int32_t chroma_start,
                           std::int32_t chroma_end) const;
    void copy_two_planes(bool flip, VideoFrame& frame, std::int32_t luma_start, std::int32_t luma_end, std::int32_t chroma_start,
                         std::int32_t chroma_end) const;
    void convert_to_rgba(bool flip, std::uint32_t* pixels, bool threaded) const;
    std::int32_t chroma_start_row(std::int32_t fragment_row) const;
};
}
