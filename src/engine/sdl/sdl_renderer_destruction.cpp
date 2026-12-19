#include "engine/sdl/sdl_opengl_renderer.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/log_function.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/gl_vertex_array.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"
#include "engine/opengl/opengl_stream_buffer.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"

#include <cstddef>
#include <cstdint>
#include <new>

namespace engine::sdl {
namespace {
using namespace opengl;

void clear_render_state_flag(RenderStateFlag flag, GLenum capability, bool enable) {
    auto& flags = render_state_flags;
    if (!has_flag(flags, flag)) {
        return;
    }
    flags &= ~flag;
    if (enable) {
        glEnable(capability);
        return;
    }
    glDisable(capability);
}
}

void SDLOpenGLRenderer::destroy_device_objects() {
    RendererContextLock const lock(this);
    auto& bases = bound_uniform_buffer_bases;
    for (GLuint index = 0; index != bases.size(); ++index) {
        if (bases[index] != uniform_buffer) {
            continue;
        }
        bases[index] = 0;
        bound_uniform_buffer = 0;
        glBindBufferBase(GL_UNIFORM_BUFFER, index, 0);
    }
    if (bound_uniform_buffer == uniform_buffer) {
        bound_uniform_buffer = 0;
        glBindBuffer(GL_UNIFORM_BUFFER, 0);
    }
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, 0);
    glDeleteBuffers(1, &uniform_buffer);
    uniform_buffer = 0;
    if (bound_array_buffer() != 0) {
        bound_array_buffer() = 0;
        ++array_buffer_bind_count;
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    if (bound_element_buffer != 0) {
        bound_element_buffer = 0;
        ++element_buffer_bind_count;
        if (auto* const vertex_array = current_vertex_array; vertex_array != nullptr) {
            vertex_array->element_buffer = 0;
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    }
    if (current_vertex_array != nullptr) {
        current_vertex_array = nullptr;
        bound_element_buffer = 0;
        glBindVertexArray(0);
    }
    auto& state_flags = render_state_flags;
    if (has_flag(state_flags, RenderStateFlag::polygon_offset)) {
        state_flags &= ~RenderStateFlag::polygon_offset;
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    auto& units = texture_units();
    for (GLuint unit_index = static_cast<GLuint>(units.size()); unit_index != 0;) {
        --unit_index;
        auto& unit = units[unit_index];
        auto const target = unit.target;
        if (target == 0) {
            continue;
        }
        unit.target = 0;
        if (unit.texture == 0) {
            continue;
        }
        unit.texture = 0;
        if (active_texture_unit() != unit_index) {
            active_texture_unit() = unit_index;
            glActiveTexture(GL_TEXTURE0 + unit_index);
        }
        glBindTexture(target, 0);
    }
    if (active_texture_unit() != 0) {
        active_texture_unit() = 0;
        glActiveTexture(GL_TEXTURE0);
    }
    light_environment_valid() &= ~LightEnvironmentValidBit::enabled;
    if (has_flag(state_flags, RenderStateFlag::depth_writes_disabled)) {
        state_flags ^= RenderStateFlag::depth_writes_disabled;
        glDepthMask(1);
    }
    clear_render_state_flag(RenderStateFlag::stencil_test, GL_STENCIL_TEST, false);
    clear_render_state_flag(RenderStateFlag::culling_disabled, GL_CULL_FACE, true);
    clear_render_state_flag(RenderStateFlag::alpha_to_coverage, GL_SAMPLE_ALPHA_TO_COVERAGE, false);
    clear_render_state_flag(RenderStateFlag::blending, GL_BLEND, false);
    glFinish();
    if (capabilities.sync_objects != 0) {
        for (auto& fence : frame_fences) {
            if (fence == nullptr) {
                continue;
            }
            glDeleteSync(fence);
            fence = nullptr;
        }
        frame_fence_index = 0;
    }
    apple_frame_fence_index = 0;
    if (strip_index_buffer != 0) {
        release_element_buffer_binding(strip_index_buffer);
        glDeleteBuffers(1, &strip_index_buffer);
        strip_index_buffer = 0;
    }
    if (auto* const scratch = index_scratch; scratch != nullptr) {
        free_aligned_elements(scratch);
        index_scratch = nullptr;
    }
    index_stream_buffer.reset();
    instance_stream_buffer.reset();
    remove_expired_shared_samplers();
    shared_samplers().clear();
    auto& free_names = free_texture_names;
    if (!free_names.empty()) {
        glDeleteTextures(static_cast<GLsizei>(free_names.size()), free_names.data());
        free_names.clear();
    }
#if !defined(__APPLE__)
    if (debug_output_requested() && capabilities.debug_output) {
        glDisable(GL_DEBUG_OUTPUT);
        log_notice("Disabling OpenGL Debug callback\n");
        glDebugMessageCallback(nullptr, nullptr);
    }
#endif
    capabilities.initialize_defaults();
    back_buffer_size() = {};
    back_buffer_format = PixelFormat::none;
    renderer_description().clear();
}
}
