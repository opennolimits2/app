#include "engine/opengl/opengl_resources.hpp"

#include "engine/opengl/opengl_draw.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"

#include <cstdint>

namespace engine::opengl {
namespace {
constexpr std::uint32_t pending_result_frames = 4;
}

bool GLOcclusionQuery::query_target(QueryType query_type, GLenum& target) {
    if (query_type == QueryType::samples_passed) {
        target = GL_SAMPLES_PASSED;
        return true;
    }
    if (query_type == QueryType::time_elapsed) {
        target = GL_TIME_ELAPSED;
        return true;
    }
    return false;
}

GLOcclusionQuery::GLOcclusionQuery(QueryType type, GLuint name) : OcclusionQuery(type), query_name(name), state(QueryState::idle) {}

GLOcclusionQuery::~GLOcclusionQuery() {
    RendererContextLock const context_lock(Renderer::instance());
    if (state == QueryState::running) {
        end();
    }
    if (query_name != 0) {
        glDeleteQueries(1, &query_name);
        query_name = 0;
    }
}

void GLOcclusionQuery::begin() {
    if (state != QueryState::idle) {
        return;
    }
    GLenum target = 0;
    if (!query_target(query_type, target)) {
        return;
    }
    glBeginQuery(target, query_name);
    result = 0;
    state = QueryState::running;
}

void GLOcclusionQuery::end() {
    if (state != QueryState::running) {
        return;
    }
    GLenum target = 0;
    if (!query_target(query_type, target)) {
        return;
    }
    glEndQuery(target);
    result = 0;
    state = QueryState::ended;
    end_frame = rendered_frame_count();
}

bool GLOcclusionQuery::fetch_result() {
    if (state == QueryState::idle) {
        return true;
    }
    if (state != QueryState::ended) {
        return false;
    }
    auto const elapsed = rendered_frame_count() - end_frame;
    GLuint value = 0;
    if (elapsed <= pending_result_frames) {
        glGetQueryObjectuiv(query_name, GL_QUERY_RESULT_AVAILABLE, &value);
        if (value == 0) {
            return false;
        }
        value = 0;
    }
    glGetQueryObjectuiv(query_name, GL_QUERY_RESULT, &value);
    result = value;
    state = QueryState::idle;
    return true;
}
}
