#pragma once

#include "engine/opengl/default_framebuffer.hpp"
#include "engine/opengl/opengl.hpp"
#include "engine/thread.hpp"

#include <cstdint>

namespace engine::opengl {
struct GLStreamBufferBase {
    virtual ~GLStreamBufferBase() = default;
    virtual void* map(std::uint64_t size, std::uint64_t minimum_size, std::uint64_t* mapped_size, std::uint64_t* offset) = 0;
    virtual bool commit(std::uint64_t size) = 0;
    virtual void bind() = 0;
    virtual GLuint name() const = 0;
    virtual bool upload(std::uint64_t size, void const* source, std::int64_t* offset) = 0;

    void unbind_array_buffer();
};
}
