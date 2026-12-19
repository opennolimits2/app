#pragma once

#include "engine/pixel_format.hpp"
#include "engine/renderer_context.hpp"

#include <cstdint>

namespace engine {

struct FrameBuffer;

enum class StartReadResult : std::uint8_t {
    failure = 0,
    finished = 1,
    pending = 2,
};

struct ReadColorPixelsCache {
    virtual ~ReadColorPixelsCache() = default;
    virtual bool start_read(RendererContext* context, FrameBuffer* frame_buffer, std::uint32_t attachment, ViewportRectangle const* viewport,
                            PixelFormat format, bool asynchronous) = 0;
    virtual bool is_read_complete() const = 0;
    virtual bool finish_read(void const* unused, bool flip_vertically, void* destination) = 0;

    std::int32_t width = 0;
    std::int32_t height = 0;
    StartReadResult start_read_result = StartReadResult::failure;
};

}
