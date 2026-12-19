#include "engine/graphics_flush.hpp"

#include "engine/index_buffer.hpp"
#include "engine/job_progress_step.hpp"
#include "engine/renderer.hpp"
#include "engine/renderer_context_lock.hpp"
#include "engine/vertex_buffer.hpp"

#include <cstddef>
#include <memory>
#include <vector>

namespace engine {

namespace {

std::size_t total_references() {
    auto total = static_cast<std::ptrdiff_t>(pooled_vertex_buffers().size());
    for (auto const& list : pooled_index_buffers()) {
        total += static_cast<std::ptrdiff_t>(list.size());
    }
    return static_cast<std::size_t>(total);
}

void flush_list(std::vector<std::weak_ptr<VertexBuffer>> const& list, JobProgressStep& step) {
    for (auto const& reference : list) {
        auto const locked = reference.lock();
        if (locked) {
            locked->upload();
        }
        step.set(1, nullptr);
    }
}

void flush_list(std::vector<std::weak_ptr<IndexBuffer>> const& list, JobProgressStep& step) {
    for (auto const& reference : list) {
        auto const locked = reference.lock();
        if (locked) {
            locked->upload_if_pending();
        }
        step.set(1, nullptr);
    }
}

}

void flush_graphics_resources(JobState* job) {
    RendererContextLock const lock(Renderer::instance());
    auto step = job->begin_progress_step(total_references());
    flush_list(pooled_vertex_buffers(), step);
    for (auto const& list : pooled_index_buffers()) {
        flush_list(list, step);
    }
}

}
