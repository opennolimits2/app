#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/pixel_format.hpp"
#include "engine/shared_resource.hpp"
#include "engine/smaa_manager.hpp"
#include "engine/texture.hpp"

#include <cstdint>

namespace engine {
struct RenderBuffer : SharedResource {
    RenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa);
    ~RenderBuffer() override;

    BitmapSize size;
    std::uint8_t msaa = 0;
    PixelFormat format = PixelFormat::none;

    std::uint32_t has_stencil() const;
};
}
