#include "engine/opengl/gl_frame_buffer.hpp"

#include "engine/allege.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/gl_render_buffer.hpp"
#include "engine/opengl/gl_renderer_context.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/render_buffer.hpp"
#include "engine/render_targets.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {
namespace {
constexpr GLenum FRAMEBUFFER_INCOMPLETE_DIMENSIONS_EXT = 0x8cd9;
constexpr GLenum FRAMEBUFFER_INCOMPLETE_FORMATS_EXT = 0x8cda;
}

}

namespace engine::opengl {

namespace {

constexpr std::uint32_t COLOR_ATTACHMENT_COUNT = 5;

}

GLenum GLFrameBuffer::attachment_target(Texture const& texture) {
    return is_multisample(texture.msaa) ? GL_TEXTURE_2D_MULTISAMPLE : GL_TEXTURE_2D;
}

GLTexture const& GLFrameBuffer::as_gl_texture(Texture const& texture) {
    return static_cast<GLTexture const&>(texture);
}

GLuint GLFrameBuffer::object_name(Texture const& texture) {
    return as_gl_texture(texture).active_texture_name;
}

GLRenderBuffer const& GLFrameBuffer::as_gl_render_buffer(RenderBuffer const& render_buffer) {
    return static_cast<GLRenderBuffer const&>(render_buffer);
}

GLuint GLFrameBuffer::object_name(RenderBuffer const& render_buffer) {
    return as_gl_render_buffer(render_buffer).name;
}

bool GLFrameBuffer::has_attachment() const {
    for (std::size_t index = 0; index < GLFrameBuffer::attachment_count; ++index) {
        if (render_buffers[index] != nullptr || textures[index] != nullptr) {
            return true;
        }
    }
    return false;
}

void GLFrameBuffer::release_attachments() {
    auto const previous = bound_framebuffer;
    bind_framebuffer_name(framebuffer_name);
    for (std::uint32_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        auto& render_buffer = render_buffers[index];
        if (render_buffer != nullptr) {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, 0x8ce0 + index,
                              GL_RENDERBUFFER, 0);
            render_buffer.reset();
        }
        auto& texture = textures[index];
        if (texture != nullptr) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, 0x8ce0 + index, attachment_target(*texture), 0, 0);
            texture.reset();
        }
    }
    if (auto& attachment = render_buffers[GLFrameBuffer::depth_attachment_index]; attachment != nullptr) {
        if (attachment->has_stencil() != 0) {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
        }
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, 0);
        attachment.reset();
    }
    if (auto& attachment = textures[GLFrameBuffer::depth_attachment_index]; attachment != nullptr) {
        auto const target = attachment_target(*attachment);
        if (attachment->has_stencil() != 0) {
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, target, 0, 0);
        }
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, target, 0, 0);
        attachment.reset();
    }
    bind_framebuffer_name(previous);
}

void GLFrameBuffer::begin_modify() {
    modifying = true;
    reset_attachment_sizes();
    auto const previous = bound_framebuffer;
    bind_framebuffer_name(framebuffer_name);
    previous_framebuffer = previous;
    first_color_srgb = false;
}

void GLFrameBuffer::attach_color_texture(RendererContext* context, std::shared_ptr<Texture> const* texture, std::int32_t index) {
    ASSERT(static_cast<std::uint32_t>(index) < COLOR_ATTACHMENT_COUNT);

    if (*texture != nullptr) {
        std::shared_ptr<RenderBuffer> const none;
        attach_color_render_buffer(context, &none, index);
    }
    textures[index] = *texture;
    auto const* const attached = textures[index].get();
    if (index == 0 && attached != nullptr) {
        first_color_srgb = as_gl_texture(*attached).srgb;
    }
    if (attached == nullptr) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, 0x8ce0 + index, GL_TEXTURE_2D, 0, 0);
        return;
    }
    glFramebufferTexture2D(GL_FRAMEBUFFER, 0x8ce0 + index, attachment_target(*attached), object_name(*attached), 0);
}

void GLFrameBuffer::attach_color_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) {
    ASSERT(static_cast<std::uint32_t>(index) < COLOR_ATTACHMENT_COUNT);

    if (*render_buffer != nullptr) {
        std::shared_ptr<Texture> const none;
        attach_color_texture(context, &none, index);
    }
    render_buffers[index] = *render_buffer;
    auto const* const attached = render_buffers[index].get();
    if (index == 0 && attached != nullptr) {
        first_color_srgb = as_gl_render_buffer(*attached).srgb;
    }
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, 0x8ce0 + index,
                              GL_RENDERBUFFER, attached != nullptr ? object_name(*attached) : 0);
}

void GLFrameBuffer::attach_depth_texture(RendererContext* context, std::shared_ptr<Texture> const* texture) {
    if (*texture != nullptr) {
        std::shared_ptr<RenderBuffer> const none;
        attach_depth_render_buffer(context, &none);
    }
    textures[depth_attachment_index] = *texture;
    auto const* const attached = textures[depth_attachment_index].get();
    if (attached == nullptr) {
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
        return;
    }
    auto const target = attachment_target(*attached);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, target, object_name(*attached), 0);
    auto const name = object_name(*attached);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, target, name != 0 && attached->has_stencil() != 0 ? name : 0, 0);
}

void GLFrameBuffer::attach_depth_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer) {
    if (*render_buffer != nullptr) {
        std::shared_ptr<Texture> const none;
        attach_depth_texture(context, &none);
    }
    render_buffers[depth_attachment_index] = *render_buffer;
    auto const* const attached = render_buffers[depth_attachment_index].get();
    if (attached == nullptr) {
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, 0);
        return;
    }
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                              GL_RENDERBUFFER, object_name(*attached));
    auto const name = object_name(*attached);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, name != 0 && attached->has_stencil() != 0 ? name : 0);
}

FrameBufferStatus GLFrameBuffer::check_status(RendererContext*, bool report) {
    if (!modifying) {
        log_error("checkStatus called outside of startModify/endModify\n");
        return FrameBufferStatus::unsupported;
    }
    reset_attachment_sizes();
    std::array<GLenum, COLOR_ATTACHMENT_COUNT> draw_buffers{};
    std::uint32_t draw_buffer_count = 0;
    for (std::uint32_t index = 0; index < COLOR_ATTACHMENT_COUNT; ++index) {
        if (auto const* render_buffer = render_buffers[index].get(); render_buffer != nullptr) {
            add_attachment_size(render_buffer->size.width, render_buffer->size.height, render_buffer->msaa);
        } else if (auto const* texture = textures[index].get(); texture != nullptr) {
            add_attachment_size(texture->size.width, texture->size.height, texture->msaa);
        } else {
            continue;
        }
        draw_buffers[draw_buffer_count++] = 0x8ce0 + index;
    }
    if (auto const* render_buffer = render_buffers[depth_attachment_index].get(); render_buffer != nullptr) {
        add_attachment_size(render_buffer->size.width, render_buffer->size.height, render_buffer->msaa);
    } else if (auto const* texture = textures[depth_attachment_index].get(); texture != nullptr) {
        add_attachment_size(texture->size.width, texture->size.height, texture->msaa);
    }
    if (auto const sizes_status = check_attachment_sizes(report); sizes_status != FrameBufferStatus::complete) {
        return sizes_status;
    }
    if (draw_buffer_count == 0) {
        draw_buffer(0);
        read_buffer(0);
    } else {
        read_buffer(draw_buffers[0]);
        if (draw_buffer_count == 1) {
            draw_buffer(draw_buffers[0]);
        } else {
            glDrawBuffers(static_cast<GLsizei>(draw_buffer_count), draw_buffers.data());
        }
    }
    auto const result = [report](char const* message, FrameBufferStatus code) {
        if (report) {
            log_warning(message);
        }
        return code;
    };
    switch (glCheckFramebufferStatus(GL_FRAMEBUFFER)) {
    case GL_FRAMEBUFFER_COMPLETE:
        return FrameBufferStatus::complete;
    case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:
        return result("Framebuffer has incomplete attachment\n", FrameBufferStatus::incomplete);
    case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT:
        return result("Framebuffer is missing attachment\n", FrameBufferStatus::incomplete);
    case FRAMEBUFFER_INCOMPLETE_DIMENSIONS_EXT:
        return result("Framebuffer has incomplete dimensions\n", FrameBufferStatus::incompatible);
    case FRAMEBUFFER_INCOMPLETE_FORMATS_EXT:
        return result("Framebuffer has incomplete formats\n", FrameBufferStatus::incompatible);
    case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER:
        return result("Framebuffer has incomplete draw buffer\n", FrameBufferStatus::incomplete);
    case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER:
        return result("Framebuffer has incomplete read buffer\n", FrameBufferStatus::incomplete);
    case GL_FRAMEBUFFER_UNSUPPORTED:
        return result("Framebuffer is unsupported\n", FrameBufferStatus::unsupported);
    case GL_FRAMEBUFFER_INCOMPLETE_MULTISAMPLE:
        return result("Framebuffer has incomplete multisample buffer\n", FrameBufferStatus::incomplete);
    default:
        return result("Framebuffer is incomplete\n", FrameBufferStatus::incompatible);
    }
}

GLFrameBuffer* GLFrameBuffer::unused_slot_twelve() {
    return this;
}

GLFrameBuffer* GLFrameBuffer::unused_slot_thirteen() {
    return this;
}

GLFrameBuffer::GLFrameBuffer(FrameBufferUsage usage, GLuint name) : FrameBuffer(usage), framebuffer_name(name) {
}

GLFrameBuffer::~GLFrameBuffer() {
    bool locked = false;
    auto* const context = RendererContext::acquire(OpenGLRenderer::instance(), &locked);
    if (has_attachment()) {
        release_attachments();
    }
    static_cast<GLRendererContext*>(context)->release_render_target(this);
    glDeleteFramebuffers(1, &framebuffer_name);
    framebuffer_name = 0;
    context->release(locked);
}

void GLFrameBuffer::end_modify(RendererContext* context) {
    if (!modifying) {
        return;
    }
    check_status(context, false);
    auto const name = previous_framebuffer;
    if (bound_framebuffer != name) {
        ++framebuffer_bind_count;
        bound_framebuffer = name;
        bind_framebuffer(GL_FRAMEBUFFER, name);
    }
    previous_framebuffer = 0;
    modifying = false;
}
}
