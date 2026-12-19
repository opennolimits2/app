#include "engine/opengl/opengl_resources.hpp"

#include "engine/opengl/gl_vertex_array.hpp"
#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_renderer.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::opengl {
namespace {
constexpr GLuint TEXTURE_UNIT_COUNT = 16;
constexpr GLuint VERTEX_ATTRIBUTE_COUNT = 16;

}

void bind_element_buffer(GLuint buffer) {
    bound_element_buffer = buffer;
    ++element_buffer_bind_count;
    auto* const vertex_array = current_vertex_array;
    if (vertex_array != nullptr) {
        vertex_array->element_buffer = buffer;
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
}

void release_array_buffer_binding(GLuint buffer) {
    if (buffer == 0 || bound_array_buffer() != buffer) {
        return;
    }
    bound_array_buffer() = 0;
    ++array_buffer_bind_count;
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void release_element_buffer_binding(GLuint buffer) {
    if (buffer == 0 || bound_element_buffer != buffer) {
        return;
    }
    bound_element_buffer = 0;
    ++element_buffer_bind_count;
    auto* const vertex_array = current_vertex_array;
    if (vertex_array != nullptr) {
        vertex_array->element_buffer = 0;
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
}

void upload_pending_uniform_arrays() {
    auto& arrays = pending_uniform_arrays();
    for (std::size_t index = 0; index < arrays.size(); ++index) {
        auto& array = arrays[index];
        if (!array.pending) {
            continue;
        }
        array.pending = false;
        glUniform4fv(array.location, array.count, &pending_uniform_values()[index][0].x);
    }
}

void unbind_sampler(void const*, GLuint sampler) {
    if (sampler == 0) {
        return;
    }
    auto& units = texture_units();
    for (GLuint unit = 0; unit < TEXTURE_UNIT_COUNT; ++unit) {
        auto& binding = units[unit];
        if (binding.sampler == sampler) {
            binding.sampler = 0;
            glBindSampler(unit, 0);
        }
    }
}

void set_vertex_attribute_arrays(std::uint32_t changed, std::uint32_t enabled) {
    for (GLuint index = 0; index < VERTEX_ATTRIBUTE_COUNT && changed != 0; ++index) {
        auto const bit = std::uint32_t{1} << index;
        if ((changed & bit) == 0) {
            continue;
        }
        if ((enabled & bit) == 0) {
            glDisableVertexAttribArray(index);
        } else {
            glEnableVertexAttribArray(index);
        }
        changed -= bit;
    }
}
}
