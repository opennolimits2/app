#include "engine/frame_stripe_copier.hpp"

#include "engine/console_front_end.hpp"
#include "engine/log_function.hpp"
#include "engine/ogg_av_stream.hpp"
#include "engine/renderer.hpp"
#include "engine/y_cb_cr_buffer.hpp"
#include "engine/y_cb_cr_plane.hpp"

#include <cstdint>

namespace engine {
void FrameStripeCopier::operator()(YCbCrBuffer const& buffer, std::int32_t const& first_fragment_row, std::int32_t const& end_fragment_row) const {
    auto const luma_start = first_fragment_row * 8;
    auto const luma_end = end_fragment_row * 8;
    auto const& luma = buffer.planes[0];
    auto const& blue_difference = buffer.planes[1];
    auto const& red_difference = buffer.planes[2];
    std::int32_t chroma_start = 0;
    std::int32_t chroma_end = 0;
    if (blue_difference.width == red_difference.width && blue_difference.height == red_difference.height) {
        chroma_start = buffer.chroma_start_row(first_fragment_row);
        chroma_end = buffer.chroma_start_row(end_fragment_row);
    }
    auto const flip = stream->flip_vertically;
    auto const& first = frame->planes[0];
    auto const& second = frame->planes[1];
    auto const& third = frame->planes[2];
    switch (stream->texture_mode) {
    case VideoTextureMode::luma_and_two_chroma:
        if (first.width != luma.width || first.height != luma.height || second.width != blue_difference.width ||
            second.height != blue_difference.height || third.width != red_difference.width || third.height != red_difference.height) {
            frame->allocate_three_planes(luma, blue_difference, red_difference);
        }
        buffer.copy_three_planes(flip, *frame, luma_start, luma_end, chroma_start, chroma_end);
        return;
    case VideoTextureMode::luma_and_interleaved_chroma:
        if (first.width != luma.width || first.height != luma.height || second.width != blue_difference.width ||
            second.height != blue_difference.height) {
            frame->allocate_two_planes(luma, blue_difference);
        }
        buffer.copy_two_planes(flip, *frame, luma_start, luma_end, chroma_start, chroma_end);
        return;
    case VideoTextureMode::rgba:
        if (first.width != luma.width || first.height != luma.height) {
            frame->allocate_rgba_plane(luma);
        }
        log_error("ChromaMode1 not implemented\n");
        return;
    }
}
}
