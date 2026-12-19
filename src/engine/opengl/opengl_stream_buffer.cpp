#include "engine/opengl/opengl_stream_buffer.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/opengl_renderer.hpp"
#include "engine/opengl/opengl_resources.hpp"

#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace engine::opengl {
namespace {
constexpr std::uint32_t DATA_ALIGNMENT = 16;
constexpr GLbitfield PERSISTENT_COHERENT_WRITE_STORAGE = 0xc2;
constexpr std::uint64_t SEGMENT_ALIGNMENT = 16;

template <StreamBufferMode mode>
constexpr GLenum buffer_target() {
    if constexpr (mode == StreamBufferMode::index) {
        return GL_ELEMENT_ARRAY_BUFFER;
    } else {
        return GL_ARRAY_BUFFER;
    }
}
}

template <StreamBufferMode mode>
GLStreamBuffer<mode>::GLStreamBuffer(std::uint64_t buffer_capacity) : capacity(buffer_capacity) {
    if (buffer_capacity == 0) {
        throw std::runtime_error("Invalid buffer size");
    }
}

template <StreamBufferMode mode>
bool GLStreamBuffer<mode>::upload(std::uint64_t size, void const* source, std::int64_t* offset) {
    if (size == 0) {
        return false;
    }
    std::uint64_t mapped_size = 0;
    auto mapped_offset = static_cast<std::uint64_t>(*offset);
    auto* const mapped = this->map(size, size, &mapped_size, &mapped_offset);
    *offset = static_cast<std::int64_t>(mapped_offset);
    if (mapped == nullptr) {
        return false;
    }
    std::memcpy(mapped, source, size);
    return this->commit(size);
}

template <StreamBufferMode mode>
void GLStreamBufferWithSingleBuffer<mode>::bind() {
    auto const name = buffer_name;
    if constexpr (mode == StreamBufferMode::index) {
        if (bound_element_buffer == name) {
            return;
        }
        bind_element_buffer(name);
    } else {
        if (bound_array_buffer() == name) {
            return;
        }
        bound_array_buffer() = name;
        ++array_buffer_bind_count;
        glBindBuffer(GL_ARRAY_BUFFER, name);
    }
}

template <StreamBufferMode mode>
GLuint GLStreamBufferWithSingleBuffer<mode>::name() const {
    return buffer_name;
}

template <StreamBufferMode mode>
bool GLStreamBufferWithSingleBuffer<mode>::has_persistent_mapping() const {
    return false;
}

template <StreamBufferMode mode>
void* BufferDataZeroGLStreamBuffer<mode>::map(std::uint64_t size, std::uint64_t, std::uint64_t* mapped_size, std::uint64_t* offset) {
    GLStreamBufferWithSingleBuffer<mode>::bind();
    auto const capacity = this->capacity;
    if (capacity < size) {
        throw std::runtime_error("Invalid minimum buffer size");
    }
    *mapped_size = capacity;
    *offset = 0;
    return data;
}

template <StreamBufferMode mode>
bool BufferDataZeroGLStreamBuffer<mode>::commit(std::uint64_t size) {
    if (size == 0) {
        return true;
    }
    if (this->capacity < size) {
        throw std::runtime_error("Too many bytes written");
    }
    glBufferData(buffer_target<mode>(), static_cast<GLsizeiptr>(size), nullptr, GL_STREAM_DRAW);
    glBufferSubData(buffer_target<mode>(), 0, static_cast<GLsizeiptr>(size), data);
    return true;
}

template <StreamBufferMode mode>
bool BufferDataZeroGLStreamBuffer<mode>::upload(std::uint64_t size, void const* source, std::int64_t* offset) {
    if (size == 0) {
        return false;
    }
    GLStreamBufferWithSingleBuffer<mode>::bind();
    if (this->capacity < size) {
        throw std::runtime_error("Invalid copy data size");
    }
    glBufferData(buffer_target<mode>(), static_cast<GLsizeiptr>(size), nullptr, GL_STREAM_DRAW);
    glBufferSubData(buffer_target<mode>(), 0, static_cast<GLsizeiptr>(size), source);
    *offset = 0;
    return true;
}

template <StreamBufferMode mode>
GLStreamBufferWithSingleBuffer<mode>::GLStreamBufferWithSingleBuffer(std::uint64_t buffer_capacity, bool allocate_storage)
    : GLStreamBuffer<mode>(buffer_capacity) {
    GLuint name = 0;
    glGenBuffers(1, &name);
    if (allocate_storage) {
        if constexpr (mode == StreamBufferMode::index) {
            if (bound_element_buffer != name) {
                bind_element_buffer(name);
            }
        } else if (bound_array_buffer() != name) {
            bound_array_buffer() = name;
            ++array_buffer_bind_count;
            glBindBuffer(GL_ARRAY_BUFFER, name);
        }
        glBufferData(buffer_target<mode>(), static_cast<GLsizeiptr>(this->capacity), nullptr, GL_STREAM_DRAW);
    }
    buffer_name = name;
}

template <StreamBufferMode mode>
BufferDataZeroGLStreamBuffer<mode>::BufferDataZeroGLStreamBuffer(std::uint64_t buffer_capacity)
    : GLStreamBufferWithSingleBuffer<mode>(buffer_capacity, true) {
    data = allocate_aligned_elements(DATA_ALIGNMENT, 1, buffer_capacity);
}

template <StreamBufferMode mode>
BufferStorageGLStreamBuffer<mode>::BufferStorageGLStreamBuffer(std::uint64_t buffer_capacity, char const* buffer_debug_name)
    : GLStreamBufferWithSingleBuffer<mode>(buffer_capacity, false), debug_name(buffer_debug_name) {
    auto const capacity = buffer_capacity;
    GLStreamBufferWithSingleBuffer<mode>::bind();
#if !defined(__APPLE__)
    glBufferStorage(buffer_target<mode>(), static_cast<GLsizeiptr>(capacity), nullptr, PERSISTENT_COHERENT_WRITE_STORAGE);
#endif
    mapped_memory = static_cast<std::uint8_t*>(
        glMapBufferRange(buffer_target<mode>(), 0, static_cast<GLsizeiptr>(capacity), PERSISTENT_COHERENT_WRITE_STORAGE));
    auto const segment = capacity / 3 / SEGMENT_ALIGNMENT * SEGMENT_ALIGNMENT;
    segment_size = segment;
    ring_segments = {{
        {.start = 0, .available = segment},
        {.start = segment, .available = segment},
        {.start = segment * 2, .available = segment},
    }};
}

template <StreamBufferMode mode>
void* BufferStorageGLStreamBuffer<mode>::map(std::uint64_t size, std::uint64_t, std::uint64_t* mapped_size, std::uint64_t* offset) {
    GLStreamBufferWithSingleBuffer<mode>::bind();
    if (segment_size < size) {
        *mapped_size = 0;
        *offset = 0;
        return nullptr;
    }
    auto* segment = &ring_segments[ring_cursor];
    if (segment->available < size) {
        segment->sync = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        ring_cursor = ring_cursor + 1 == ring_segments.size() ? 0 : ring_cursor + 1;
        segment = &ring_segments[ring_cursor];
        segment->available = segment_size;
        segment->used = 0;
        auto sync = segment->sync;
        if (sync != nullptr) {
            wait_for_fence(&sync, false);
            glDeleteSync(sync);
            segment->sync = nullptr;
        }
    }
    *mapped_size = segment->available;
    auto const position = segment->start + segment->used;
    *offset = position;
    return mapped_memory + position;
}

template <StreamBufferMode mode>
bool BufferStorageGLStreamBuffer<mode>::commit(std::uint64_t size) {
#if !defined(__APPLE__)
    if (persistently_mapped_flag) {
        glMemoryBarrier(GL_CLIENT_MAPPED_BUFFER_BARRIER_BIT);
    }
#endif
    auto& segment = ring_segments[ring_cursor];
    segment.available -= size;
    segment.used += size;
    return true;
}

template <StreamBufferMode mode>
bool BufferStorageGLStreamBuffer<mode>::has_persistent_mapping() const {
    return true;
}

template <StreamBufferMode mode>
GLStreamBufferWithSingleBuffer<mode>::~GLStreamBufferWithSingleBuffer() {
    auto const name = buffer_name;
    if (name == 0) {
        return;
    }
    if constexpr (mode == StreamBufferMode::index) {
        release_element_buffer_binding(name);
    } else {
        release_array_buffer_binding(name);
    }
    glDeleteBuffers(1, &name);
    buffer_name = 0;
}

template <StreamBufferMode mode>
BufferDataZeroGLStreamBuffer<mode>::~BufferDataZeroGLStreamBuffer() {
    if (data != nullptr) {
        free_aligned_elements(data);
        data = nullptr;
    }
}

template <StreamBufferMode mode>
BufferStorageGLStreamBuffer<mode>::~BufferStorageGLStreamBuffer() {
    if (mapped_memory != nullptr) {
        auto const mapped_name = this->buffer_name;
        if constexpr (mode == StreamBufferMode::index) {
            if (bound_element_buffer != mapped_name) {
                bind_element_buffer(mapped_name);
            }
            glUnmapBuffer(GL_ELEMENT_ARRAY_BUFFER);
        } else {
            if (bound_array_buffer() != mapped_name) {
                bound_array_buffer() = mapped_name;
                ++array_buffer_bind_count;
                glBindBuffer(GL_ARRAY_BUFFER, mapped_name);
            }
            glUnmapBuffer(GL_ARRAY_BUFFER);
        }
        mapped_memory = nullptr;
    }
    for (auto& segment : ring_segments) {
        if (segment.sync != nullptr) {
            glClientWaitSync(segment.sync, GL_SYNC_FLUSH_COMMANDS_BIT, ~GLuint64{0});
            glDeleteSync(segment.sync);
            segment.sync = nullptr;
        }
    }
    if constexpr (mode == StreamBufferMode::index) {
        if (bound_element_buffer != 0) {
            bind_element_buffer(0);
        }
    } else {
        if (bound_array_buffer() != 0) {
            bound_array_buffer() = 0;
            ++array_buffer_bind_count;
            glBindBuffer(GL_ARRAY_BUFFER, 0);
        }
    }
}

GLStreamBufferBase* create_buffer_storage_stream_buffer(StreamBufferMode mode, std::uint32_t capacity, char const* name) {
    if (mode == StreamBufferMode::index) {
        return new BufferStorageGLStreamBuffer<StreamBufferMode::index>(capacity, name);
    }
    return new BufferStorageGLStreamBuffer<StreamBufferMode::vertex>(capacity, name);
}

GLStreamBufferBase* create_buffer_data_zero_stream_buffer(StreamBufferMode mode, std::uint32_t capacity) {
    if (mode == StreamBufferMode::index) {
        return new BufferDataZeroGLStreamBuffer<StreamBufferMode::index>(capacity);
    }
    return new BufferDataZeroGLStreamBuffer<StreamBufferMode::vertex>(capacity);
}

template struct GLStreamBuffer<StreamBufferMode::vertex>;
template struct GLStreamBuffer<StreamBufferMode::index>;
template struct GLStreamBufferWithSingleBuffer<StreamBufferMode::vertex>;
template struct GLStreamBufferWithSingleBuffer<StreamBufferMode::index>;
template struct BufferDataZeroGLStreamBuffer<StreamBufferMode::vertex>;
template struct BufferDataZeroGLStreamBuffer<StreamBufferMode::index>;
template struct BufferStorageGLStreamBuffer<StreamBufferMode::vertex>;
template struct BufferStorageGLStreamBuffer<StreamBufferMode::index>;
}
