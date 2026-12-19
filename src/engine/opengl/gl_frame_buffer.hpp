#pragma once

#include "engine/application_callback_handler.hpp"
#include "engine/frame_buffer.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/gl_render_buffer.hpp"
#include "engine/opengl/gl_texture.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/read_color_pixels_cache.hpp"
#include "engine/render_buffer.hpp"
#include "engine/renderer_context.hpp"
#include "engine/thread.hpp"

#include <cstdint>
#include <memory>

namespace engine::opengl {
struct GLFrameBuffer : FrameBuffer {
    GLFrameBuffer(FrameBufferUsage usage, GLuint name);
    ~GLFrameBuffer() override;
    void begin_modify() override;
    void attach_color_texture(RendererContext* context, std::shared_ptr<Texture> const* texture, std::int32_t index) override;
    void attach_color_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer, std::int32_t index) override;
    void attach_depth_texture(RendererContext* context, std::shared_ptr<Texture> const* texture) override;
    void attach_depth_render_buffer(RendererContext* context, std::shared_ptr<RenderBuffer> const* render_buffer) override;
    FrameBufferStatus check_status(RendererContext* context, bool report) override;
    void end_modify(RendererContext* context) override;
    GLFrameBuffer* unused_slot_twelve() override;
    GLFrameBuffer* unused_slot_thirteen() override;

    GLuint framebuffer_name = 0;
    GLuint previous_framebuffer = 0;
    bool first_color_srgb = false;
    bool modifying = false;

    bool has_attachment() const;
    void release_attachments();

private:
    static GLenum attachment_target(Texture const& texture);
    static GLTexture const& as_gl_texture(Texture const& texture);
    static GLuint object_name(Texture const& texture);
    static GLRenderBuffer const& as_gl_render_buffer(RenderBuffer const& render_buffer);
    static GLuint object_name(RenderBuffer const& render_buffer);
};
}
