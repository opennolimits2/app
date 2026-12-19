#include "engine/opengl/gl_frame_buffer.hpp"

#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/shared_resource_class.hpp"
#include "engine/transparent_queue.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace engine::opengl {

std::int32_t& unpack_alignment_cache() {
    static std::int32_t alignment = 4;
    return alignment;
}

BlendFunction& blend_function_cache() {
    static BlendFunction function;
    return function;
}

StencilState& stencil_state() {
    static StencilState state = {
        .function = GL_ALWAYS,
        .value_mask = -1,
        .fail = GL_KEEP,
        .depth_fail = GL_KEEP,
        .depth_pass = GL_KEEP,
    };
    return state;
}

GLint& stencil_reference() {
    static GLint reference = 0;
    return reference;
}

GLenum& depth_function_cache() {
    static GLenum function = 0;
    return function;
}

Vector4<float>& current_light_direction() {
    static Vector4<float> direction = Vector4<float>{.x = 0, .y = 0, .z = 0, .w = 1};
    return direction;
}

Vector4<float>& current_light_color() {
    static Vector4<float> color = {};
    return color;
}

gui::Rect& mirror_viewport() {
    static gui::Rect viewport;
    return viewport;
}

GLFrameBuffer*& current_render_target() {
    static GLFrameBuffer* target = nullptr;
    return target;
}

std::array<TextureUnitBinding, 16>& texture_units() {
    static std::array<TextureUnitBinding, 16> units = {};
    return units;
}

GLuint& active_texture_unit() {
    static GLuint unit = 0;
    return unit;
}

GLuint& bound_array_buffer() {
    static GLuint buffer = 0;
    return buffer;
}

std::string& renderer_description() {
    static std::string description;
    return description;
}

std::array<std::array<Vector4<float>, 0x400>, 2>& pending_uniform_values() {
    static std::array<std::array<Vector4<float>, 0x400>, 2> values = {};
    return values;
}

std::vector<std::weak_ptr<GLSharedSampler>>& shared_samplers() {
    static std::vector<std::weak_ptr<GLSharedSampler>> samplers;
    return samplers;
}

std::array<PendingUniformArray, 2>& pending_uniform_arrays() {
    static std::array<PendingUniformArray, 2> arrays = {{{.location = -1}, {.location = -1}}};
    return arrays;
}

SharedResourceClass& shader_program_resource_class() {
    static SharedResourceClass resource_class;
    return resource_class;
}

}
