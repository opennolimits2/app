#pragma once

#include "engine/opengl/opengl.hpp"

namespace engine::opengl {

void bind_framebuffer(GLenum target, GLuint name);
void draw_buffer(GLenum mode);
void read_buffer(GLenum mode);
void get_integerv(GLenum name, GLint* values);
void get_framebuffer_attachment_parameteriv(GLenum target, GLenum attachment, GLenum name, GLint* value);
void read_pixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void* pixels);
void copy_tex_sub_image_2d(GLenum target, GLint level, GLint x_offset, GLint y_offset, GLint x, GLint y, GLsizei width, GLsizei height);
void blit_framebuffer(GLint source_x0, GLint source_y0, GLint source_x1, GLint source_y1, GLint destination_x0, GLint destination_y0,
                      GLint destination_x1, GLint destination_y1, GLbitfield mask, GLenum filter);

}
