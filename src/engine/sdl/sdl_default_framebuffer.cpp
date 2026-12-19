#include "engine/sdl/sdl_default_framebuffer.hpp"

#include "engine/opengl/default_framebuffer.hpp"
#include "engine/sdl/sdl_native.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace engine::sdl {

namespace {

struct Buffers {
    GLuint framebuffer = 0;
    GLuint color = 0;
    GLuint depth_stencil = 0;

    void delete_buffers() const;
};

struct ResolveBuffers {
    GLuint framebuffer = 0;
    GLuint color = 0;

    void delete_resolve_buffers() const {
        glDeleteFramebuffers(1, &framebuffer);
        glDeleteRenderbuffers(1, &color);
    }
};

struct DefaultFramebuffer {
    bool installed = false;
    SDL_Window* window = nullptr;
    Buffers buffers;
    ResolveBuffers resolve;
    GLsizei samples = 0;
    GLint width = 0;
    GLint height = 0;

    static DefaultFramebuffer& instance();
    BackBufferSize drawable_extent() const;
    void ensure_size();
    template <typename Call>
    void with_resolved_read(Call call);
};

DefaultFramebuffer& DefaultFramebuffer::instance() {
    static DefaultFramebuffer framebuffer;
    return framebuffer;
}

BackBufferSize DefaultFramebuffer::drawable_extent() const {
    int pixel_width = 0;
    int pixel_height = 0;
    SDL_GetWindowSizeInPixels(window, &pixel_width, &pixel_height);
    return {.width = pixel_width, .height = pixel_height};
}

GLint integer_query(GLenum name) {
    GLint value = 0;
    glGetIntegerv(name, &value);
    return value;
}

GLenum color_attachment(GLenum mode) {
    if (mode == GL_FRONT || mode == GL_BACK || mode == GL_FRONT_AND_BACK || mode == GL_FRONT_LEFT || mode == GL_BACK_LEFT) {
        return GL_COLOR_ATTACHMENT0;
    }
    return mode;
}

GLenum buffer_query(GLenum attachment) {
    return attachment == GL_COLOR_ATTACHMENT0 ? GL_BACK : attachment;
}

void allocate_storage(GLenum format, GLint width, GLint height, GLsizei samples) {
    if (samples < 1) {
        glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
        return;
    }
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, format, width, height);
}

Buffers create_buffers(GLint width, GLint height, GLsizei samples) {
    auto const previous_render_buffer = static_cast<GLuint>(integer_query(GL_RENDERBUFFER_BINDING));
    Buffers buffers;
    glGenRenderbuffers(1, &buffers.color);
    glBindRenderbuffer(GL_RENDERBUFFER, buffers.color);
    allocate_storage(0x8c43, width, height, samples);
    glGenRenderbuffers(1, &buffers.depth_stencil);
    glBindRenderbuffer(GL_RENDERBUFFER, buffers.depth_stencil);
    allocate_storage(GL_DEPTH24_STENCIL8, width, height, samples);
    glBindRenderbuffer(GL_RENDERBUFFER, previous_render_buffer);
    glGenFramebuffers(1, &buffers.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers.framebuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, 0x8ce0, GL_RENDERBUFFER, buffers.color);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, buffers.depth_stencil);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_STENCIL_ATTACHMENT, GL_RENDERBUFFER, buffers.depth_stencil);
    return buffers;
}

ResolveBuffers create_resolve_buffers(GLint width, GLint height) {
    auto const previous_render_buffer = static_cast<GLuint>(integer_query(GL_RENDERBUFFER_BINDING));
    ResolveBuffers buffers;
    glGenRenderbuffers(1, &buffers.color);
    glBindRenderbuffer(GL_RENDERBUFFER, buffers.color);
    allocate_storage(0x8c43, width, height, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, previous_render_buffer);
    glGenFramebuffers(1, &buffers.framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, buffers.framebuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, 0x8ce0, GL_RENDERBUFFER, buffers.color);
    return buffers;
}

void Buffers::delete_buffers() const {
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(1, &color);
    glDeleteRenderbuffers(1, &depth_stencil);
}

void blit_color(GLuint source, GLuint destination, GLint width, GLint height) {
    auto const scissor_enabled = glIsEnabled(GL_SCISSOR_TEST) != 0;
    if (scissor_enabled) {
        glDisable(GL_SCISSOR_TEST);
    }
    auto const srgb_enabled = glIsEnabled(0x8db9) != 0;
    if (srgb_enabled) {
        glDisable(0x8db9);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, source);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, destination);
    glBlitFramebuffer(0, 0, width, height, 0, 0, width, height, 0x4000, GL_NEAREST);
    if (srgb_enabled) {
        glEnable(0x8db9);
    }
    if (scissor_enabled) {
        glEnable(GL_SCISSOR_TEST);
    }
}

void restore_bindings(GLuint draw, GLuint read) {
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, read);
}

void DefaultFramebuffer::ensure_size() {
    auto const extent = drawable_extent();
    if (extent.width == width && extent.height == height) {
        return;
    }
    if (extent.width < 1 || extent.height < 1) {
        return;
    }
    auto const draw = static_cast<GLuint>(integer_query(GL_FRAMEBUFFER_BINDING));
    auto const read = static_cast<GLuint>(integer_query(GL_READ_FRAMEBUFFER_BINDING));
    auto const old_buffers = buffers;
    auto const new_buffers = create_buffers(extent.width, extent.height, samples);
    blit_color(old_buffers.framebuffer, new_buffers.framebuffer, std::min(width, extent.width),
               std::min(height, extent.height));
    buffers = new_buffers;
    if (samples > 0) {
        resolve.delete_resolve_buffers();
        resolve = create_resolve_buffers(extent.width, extent.height);
    }
    width = extent.width;
    height = extent.height;
    restore_bindings(draw == old_buffers.framebuffer ? new_buffers.framebuffer : draw,
                     read == old_buffers.framebuffer ? new_buffers.framebuffer : read);
    old_buffers.delete_buffers();
}

template <typename Call>
void DefaultFramebuffer::with_resolved_read(Call call) {
    auto const own = buffers.framebuffer;
    if (samples < 1 || static_cast<GLuint>(integer_query(GL_READ_FRAMEBUFFER_BINDING)) != own) {
        call();
        return;
    }
    auto const draw = static_cast<GLuint>(integer_query(GL_FRAMEBUFFER_BINDING));
    blit_color(own, resolve.framebuffer, width, height);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, draw);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, resolve.framebuffer);
    call();
    glBindFramebuffer(GL_READ_FRAMEBUFFER, own);
}

}

std::int32_t maximum_multisample_samples() {
    GLint value = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &value);
    return value;
}

std::int32_t install_default_framebuffer(NativeWindow const& window, std::int32_t requested_samples) {
    auto& redirect = DefaultFramebuffer::instance();
    if (redirect.installed) {
        return redirect.samples;
    }
    redirect.window = native_window(window);
    auto const extent = redirect.drawable_extent();
    if (extent.width < 1 || extent.height < 1) {
        std::fprintf(stderr, "default framebuffer redirect unavailable, empty drawable\n");
        return 0;
    }
    auto const draw = static_cast<GLuint>(integer_query(GL_FRAMEBUFFER_BINDING));
    auto const read = static_cast<GLuint>(integer_query(GL_READ_FRAMEBUFFER_BINDING));
    auto samples = std::min(requested_samples, maximum_multisample_samples());
    if (samples < 2) {
        samples = 0;
    }
    auto buffers = create_buffers(extent.width, extent.height, samples);
    if (samples > 0 && glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "multisampled default framebuffer incomplete, antialiasing stays off\n");
        buffers.delete_buffers();
        samples = 0;
        buffers = create_buffers(extent.width, extent.height, samples);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        std::fprintf(stderr, "default framebuffer redirect unavailable, framebuffer incomplete\n");
        buffers.delete_buffers();
        restore_bindings(draw, read);
        return 0;
    }
    redirect.buffers = buffers;
    redirect.samples = samples;
    if (samples > 0) {
        redirect.resolve = create_resolve_buffers(extent.width, extent.height);
    }
    redirect.width = extent.width;
    redirect.height = extent.height;
    redirect.installed = true;
    restore_bindings(draw == 0 ? buffers.framebuffer : draw, read == 0 ? buffers.framebuffer : read);
    return samples;
}

PresentedBindings present_default_framebuffer() {
    auto& redirect = DefaultFramebuffer::instance();
    if (!redirect.installed) {
        return {.draw = 0, .read = 0};
    }
    redirect.ensure_size();
    auto const draw = static_cast<GLuint>(integer_query(GL_FRAMEBUFFER_BINDING));
    auto const read = static_cast<GLuint>(integer_query(GL_READ_FRAMEBUFFER_BINDING));
    if (redirect.samples > 0) {
        blit_color(redirect.buffers.framebuffer, redirect.resolve.framebuffer, redirect.width, redirect.height);
        blit_color(redirect.resolve.framebuffer, 0, redirect.width, redirect.height);
    } else {
        blit_color(redirect.buffers.framebuffer, 0, redirect.width, redirect.height);
    }
    return {.draw = draw, .read = read};
}

void PresentedBindings::restore() const {
    if (!DefaultFramebuffer::instance().installed) {
        return;
    }
    restore_bindings(draw, read);
}

void release_default_framebuffer() {
    auto& redirect = DefaultFramebuffer::instance();
    if (!redirect.installed) {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    redirect.buffers.delete_buffers();
    if (redirect.samples > 0) {
        redirect.resolve.delete_resolve_buffers();
    }
    redirect = {};
}

}

namespace engine::opengl {

void bind_framebuffer(GLenum target, GLuint name) {
    if (!sdl::DefaultFramebuffer::instance().installed) {
        glBindFramebuffer(target, name);
        return;
    }
    if (name == 0) {
        sdl::DefaultFramebuffer::instance().ensure_size();
        name = sdl::DefaultFramebuffer::instance().buffers.framebuffer;
    }
    glBindFramebuffer(target, name);
}

void draw_buffer(GLenum mode) {
    glDrawBuffer(sdl::DefaultFramebuffer::instance().installed ? sdl::color_attachment(mode) : mode);
}

void read_buffer(GLenum mode) {
    glReadBuffer(sdl::DefaultFramebuffer::instance().installed ? sdl::color_attachment(mode) : mode);
}

void get_integerv(GLenum name, GLint* values) {
    auto const& redirect = sdl::DefaultFramebuffer::instance();
    glGetIntegerv(name, values);
    if (!redirect.installed) {
        return;
    }
    auto const own = static_cast<GLint>(redirect.buffers.framebuffer);
    if ((name == GL_FRAMEBUFFER_BINDING || name == GL_READ_FRAMEBUFFER_BINDING) && *values == own) {
        *values = 0;
        return;
    }
    auto const draw_query = name == GL_DRAW_BUFFER && sdl::integer_query(GL_FRAMEBUFFER_BINDING) == own;
    auto const read_query = name == GL_READ_BUFFER && sdl::integer_query(GL_READ_FRAMEBUFFER_BINDING) == own;
    if (draw_query || read_query) {
        *values = static_cast<GLint>(sdl::buffer_query(static_cast<GLenum>(*values)));
    }
}

void get_framebuffer_attachment_parameteriv(GLenum target, GLenum attachment, GLenum name, GLint* value) {
    if (!sdl::DefaultFramebuffer::instance().installed) {
        glGetFramebufferAttachmentParameteriv(target, attachment, name, value);
        return;
    }
    if (attachment == GL_DEPTH) {
        attachment = GL_DEPTH_ATTACHMENT;
    } else if (attachment == GL_STENCIL) {
        attachment = GL_STENCIL_ATTACHMENT;
    } else {
        attachment = sdl::color_attachment(attachment);
    }
    glGetFramebufferAttachmentParameteriv(target, attachment, name, value);
}

void read_pixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels) {
    sdl::DefaultFramebuffer::instance().with_resolved_read([&] { glReadPixels(x, y, width, height, format, type, pixels); });
}

void copy_tex_sub_image_2d(GLenum target, GLint level, GLint x_offset, GLint y_offset, GLint x, GLint y, GLsizei width, GLsizei height) {
    sdl::DefaultFramebuffer::instance().with_resolved_read([&] { glCopyTexSubImage2D(target, level, x_offset, y_offset, x, y, width, height); });
}

void blit_framebuffer(GLint source_x0, GLint source_y0, GLint source_x1, GLint source_y1, GLint destination_x0, GLint destination_y0,
                      GLint destination_x1, GLint destination_y1, GLbitfield mask, GLenum filter) {
    sdl::DefaultFramebuffer::instance().with_resolved_read([&] {
        glBlitFramebuffer(source_x0, source_y0, source_x1, source_y1, destination_x0, destination_y0, destination_x1, destination_y1, mask, filter);
    });
}

}
