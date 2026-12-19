#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"

#include "engine/frame_buffer.hpp"
#include "engine/log_function.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <utility>

namespace engine {

namespace {

constexpr std::size_t COLOR_ATTACHMENT_COUNT = 5;
constexpr std::int32_t FALLBACK_DEPTH_BUFFER_SLOT = 0;

struct FrameBufferAttachments {
    std::array<std::shared_ptr<RenderBuffer>, COLOR_ATTACHMENT_COUNT> color_render_buffers;
    std::array<std::shared_ptr<Texture>, COLOR_ATTACHMENT_COUNT> color_textures;
    std::shared_ptr<RenderBuffer> depth_render_buffer;
    std::shared_ptr<Texture> depth_texture;
};

struct AttachmentSize {
    std::int32_t width = 0;
    std::int32_t height = 0;
    std::uint8_t msaa = 0;
};

void collect(FrameBufferAttachments& attachments, FrameBufferElement const& element) {
    std::shared_ptr<Texture> texture;
    std::shared_ptr<RenderBuffer> render_buffer;
    if (element.type == FrameBufferElementType::texture) {
        texture = element.texture;
        if (texture == nullptr) {
            throw_runtime_exception("invalid frame buffer element obj");
        }
    } else if (element.type == FrameBufferElementType::render_buffer) {
        render_buffer = element.render_buffer;
        if (render_buffer == nullptr) {
            throw_runtime_exception("invalid frame buffer element obj");
        }
    } else {
        throw_runtime_exception("invalid frame buffer element type");
    }
    auto const attachment = static_cast<std::uint32_t>(element.slot);
    if (attachment - (static_cast<std::uint32_t>(FrameBufferSlot::color0)) < 8) {
        if (attachment > static_cast<std::uint32_t>(FrameBufferSlot::color4)) {
            throw_runtime_exception("invalid frame buffer attachment");
        }
        auto const index = attachment - (static_cast<std::uint32_t>(FrameBufferSlot::color0));
        if (render_buffer != nullptr) {
            attachments.color_render_buffers[index] = render_buffer;
        }
        if (texture != nullptr) {
            attachments.color_textures[index] = texture;
        }
        return;
    }
    if (element.slot != FrameBufferSlot::depth) {
        throw_runtime_exception("invalid frame buffer attachment");
    }
    if (render_buffer != nullptr) {
        attachments.depth_render_buffer = render_buffer;
    }
    if (texture != nullptr) {
        attachments.depth_texture = texture;
    }
}

void validate(FrameBufferAttachments const& attachments) {
    auto unique = true;
    auto any = false;
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        if (attachments.color_render_buffers[index] != nullptr) {
            unique = unique && attachments.color_textures[index] == nullptr;
            any = true;
        } else {
            any = any || attachments.color_textures[index] != nullptr;
        }
    }
    if (attachments.depth_render_buffer != nullptr) {
        unique = unique && attachments.depth_texture == nullptr;
    } else if (attachments.depth_texture == nullptr && !any) {
        throw_runtime_exception("empty frame buffer attachment specification");
    }
    if (!unique) {
        throw_runtime_exception("multiple frame buffer attachment specification");
    }
}

}

IntrusivePointer<FrameBuffer> build_frame_buffer(FrameBufferUsage usage, std::size_t count, FrameBufferElement const* elements) {
    IntrusivePointer<FrameBuffer> result;
    FrameBufferAttachments attachments;
    std::shared_ptr<RenderBuffer> fallback_depth_buffer;
    for (auto const& element : std::span(elements, count)) {
        collect(attachments, element);
    }
    validate(attachments);
    auto* const renderer = Renderer::instance();
    result = renderer->create_frame_buffer(usage);
    auto* const frame_buffer = result.get();
    if (frame_buffer == nullptr) {
        return result;
    }
    bool locked = false;
    auto* const context = RendererContext::acquire(renderer, &locked);
    frame_buffer->begin_modify();
    for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        auto const slot = static_cast<std::int32_t>(index);
        if (attachments.color_textures[index] != nullptr) {
            frame_buffer->attach_color_texture(context, &attachments.color_textures[index], slot);
        } else if (attachments.color_render_buffers[index] != nullptr) {
            frame_buffer->attach_color_render_buffer(context, &attachments.color_render_buffers[index], slot);
        }
    }
    if (attachments.depth_texture != nullptr) {
        frame_buffer->attach_depth_texture(context, &attachments.depth_texture);
    } else if (attachments.depth_render_buffer != nullptr) {
        frame_buffer->attach_depth_render_buffer(context, &attachments.depth_render_buffer);
    } else if (frame_buffer->check_status(context, false) != FrameBufferStatus::complete) {
        AttachmentSize size;
        auto found = false;
        for (std::size_t index = 0; index < COLOR_ATTACHMENT_COUNT && !found; ++index) {
            if (auto const* texture = attachments.color_textures[index].get(); texture != nullptr) {
                size = {.width = texture->size.width, .height = texture->size.height, .msaa = texture->msaa};
                found = true;
            } else if (auto const* render_buffer = attachments.color_render_buffers[index].get(); render_buffer != nullptr) {
                size = {.width = render_buffer->size.width, .height = render_buffer->size.height, .msaa = render_buffer->msaa};
                found = true;
            }
        }
        if (found && size.width != 0 && size.height != 0 && size.msaa != UINT8_MAX) {
            gui::Size const depth_size = {.width = size.width, .height = size.height};
            fallback_depth_buffer = create_shared_render_buffer(PixelFormat::depth24, false, &depth_size, FALLBACK_DEPTH_BUFFER_SLOT, size.msaa);
            if (fallback_depth_buffer != nullptr) {
                frame_buffer->attach_depth_render_buffer(context, &fallback_depth_buffer);
            }
        }
    }
    auto const status = frame_buffer->check_status(context, true);
    if (status == FrameBufferStatus::complete) {
        frame_buffer->end_modify(context);
    } else {
        if (status == FrameBufferStatus::incomplete) {
            log_warning("Cannot create framebuffer: Incomplete\n");
        } else if (status == FrameBufferStatus::incompatible) {
            log_warning("Cannot create framebuffer: Incompatible\n");
        } else {
            log_warning("Cannot create framebuffer: Code=%d\n", static_cast<std::int32_t>(status));
        }
        frame_buffer->end_modify(context);
        result.reset();
    }
    context->release(locked);
    return result;
}

}
