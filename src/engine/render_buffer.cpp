#include "engine/render_buffer.hpp"

#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/texture.hpp"

#include <cstdint>

namespace engine {
std::uint32_t RenderBuffer::has_stencil() const {
    return format == PixelFormat::depth24_stencil8 ? 8 : 0;
}

RenderBuffer::~RenderBuffer() {
    render_buffer_memory -= texture_byte_size(size.width, size.height, format, msaa);
    unregister_renderer_object();
}

RenderBuffer::RenderBuffer(PixelFormat buffer_format, BitmapSize const* buffer_size, std::uint8_t buffer_msaa)
    : size(*buffer_size), msaa(buffer_msaa), format(buffer_format) {
    render_buffer_memory += texture_byte_size(size.width, size.height, buffer_format, buffer_msaa);
    register_renderer_object();
}
}
