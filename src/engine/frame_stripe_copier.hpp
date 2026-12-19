#pragma once

#include "engine/ogg_av_stream.hpp"
#include "engine/semaphore.hpp"
#include "engine/y_cb_cr_buffer.hpp"

#include <cstdint>

namespace engine {
struct VideoFrame;
struct YCbCrBuffer;

struct FrameStripeCopier {
    VideoFrame* frame = nullptr;
    OggAVStream* stream = nullptr;

    void operator()(YCbCrBuffer const& buffer, std::int32_t const& first_fragment_row, std::int32_t const& end_fragment_row) const;
};
}
