#pragma once

#include "engine/bitmap_size.hpp"
#include "engine/frame_statistics.hpp"
#include "engine/index_buffer.hpp"
#include "engine/occlusion_query.hpp"
#include "engine/opengl/gl_read_color_pixels_cache.hpp"
#include "engine/opengl/gl_shared_sampler.hpp"
#include "engine/opengl/gl_vertex_array.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/sampler_parameters.hpp"
#include "engine/pixel_format.hpp"
#include "engine/renderer_context.hpp"
#include "engine/texture.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace engine::opengl {
struct GLSharedSampler;
enum class RenderStateFlag : std::uint32_t;

enum class QueryState : std::uint8_t {
    idle = 0,
    running = 1,
    ended = 2,
};

struct GLOcclusionQuery : OcclusionQuery {
    GLOcclusionQuery(QueryType type, GLuint name);
    ~GLOcclusionQuery() override;

    GLuint query_name = 0;
    QueryState state = QueryState::idle;
    std::uint32_t end_frame = 0;

    void begin() override;
    void end() override;
    bool fetch_result() override;

private:
    static bool query_target(QueryType query_type, GLenum& target);
};

using OwnedOcclusionQuery = std::unique_ptr<GLOcclusionQuery>;

void remove_expired_shared_samplers();

struct PendingUniformArray {
    GLint location = 0;
    GLsizei count = 0;
    bool pending = false;
};

inline GLVertexArray* current_vertex_array = nullptr;
std::array<PendingUniformArray, 2>& pending_uniform_arrays();

void bind_element_buffer(GLuint buffer);
void release_array_buffer_binding(GLuint buffer);
void release_element_buffer_binding(GLuint buffer);
void upload_pending_uniform_arrays();
void unbind_sampler(void const* unused, GLuint sampler);
std::vector<std::weak_ptr<GLSharedSampler>>& shared_samplers();
void set_vertex_attribute_arrays(std::uint32_t changed, std::uint32_t enabled);
}
