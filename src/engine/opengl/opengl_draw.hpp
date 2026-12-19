#pragma once

#include "engine/dynamic_draw.hpp"
#include "engine/game_object.hpp"
#include "engine/index_list.hpp"
#include "engine/index_range.hpp"
#include "engine/matrix_state.hpp"
#include "engine/opengl/gl_index_buffer.hpp"
#include "engine/opengl/gl_renderer_context.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/gl_vertex_array.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_vertex_buffer.hpp"
#include "engine/program_environment.hpp"
#include "engine/render_program.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::opengl {

struct VertexArrayCacheEntry {
    std::unique_ptr<GLVertexArray> vertex_array;
    std::uint32_t attribute_mask = 0;
    std::uint32_t last_use = 0;
};

inline bool instanced_drawing = false;
GLenum& depth_function_cache();
inline GLuint current_program{};

void apply_state_uniform_group(DrawCommand const& draw);
void write_uniform_array_entries(EnvironmentUniforms const& uniforms, GameObject const* object);
std::array<std::array<Vector4<float>, 0x400>, 2>& pending_uniform_values();
void apply_material_parameters(void const* unused, RenderQueue const* queue, std::vector<QueueCommand> const& commands, GameObject const* object);

void upload_uniform_entries(EnvironmentUniforms const& uniforms, GameObject const* object);
void apply_object_uniforms(DrawCommand const& draw, GameObject const* object);

}
