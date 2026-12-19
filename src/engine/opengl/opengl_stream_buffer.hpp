#pragma once

#include "engine/opengl/gl_stream_buffer_base.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/opengl/opengl_renderer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::opengl {

template <StreamBufferMode mode>
struct GLStreamBuffer : GLStreamBufferBase {
    explicit GLStreamBuffer(std::uint64_t buffer_capacity);
    bool upload(std::uint64_t size, void const* source, std::int64_t* offset) override;

    std::uint64_t capacity = 0;
};

template <StreamBufferMode mode>
struct GLStreamBufferWithSingleBuffer : GLStreamBuffer<mode> {
    GLStreamBufferWithSingleBuffer(std::uint64_t buffer_capacity, bool allocate_storage);
    ~GLStreamBufferWithSingleBuffer() override;
    void bind() override;
    GLuint name() const override;
    virtual bool has_persistent_mapping() const;

    GLuint buffer_name = 0;
};

template <StreamBufferMode mode>
struct BufferDataZeroGLStreamBuffer : GLStreamBufferWithSingleBuffer<mode> {
    explicit BufferDataZeroGLStreamBuffer(std::uint64_t buffer_capacity);
    ~BufferDataZeroGLStreamBuffer() override;
    void* map(std::uint64_t size, std::uint64_t minimum_size, std::uint64_t* mapped_size, std::uint64_t* offset) override;
    bool commit(std::uint64_t size) override;
    bool upload(std::uint64_t size, void const* source, std::int64_t* offset) override;

    void* data = nullptr;
};

struct StreamBufferSegment {
    GLsync sync = nullptr;
    std::uint64_t start = 0;
    std::uint64_t available = 0;
    std::uint64_t used = 0;
};

template <StreamBufferMode mode>
struct BufferStorageGLStreamBuffer : GLStreamBufferWithSingleBuffer<mode> {
    BufferStorageGLStreamBuffer(std::uint64_t buffer_capacity, char const* buffer_debug_name);
    ~BufferStorageGLStreamBuffer() override;
    void* map(std::uint64_t size, std::uint64_t minimum_size, std::uint64_t* mapped_size, std::uint64_t* offset) override;
    bool commit(std::uint64_t size) override;
    bool has_persistent_mapping() const override;

    std::uint8_t* mapped_memory = nullptr;
    std::array<StreamBufferSegment, 3> ring_segments = {};
    std::uint32_t ring_cursor = 0;
    std::uint64_t segment_size = 0;
    std::string debug_name;
    bool persistently_mapped_flag = false;
};

}
