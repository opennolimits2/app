#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::Tools {
struct SharedConstMemoryBlob : RefObject {
    ~SharedConstMemoryBlob() override;

    std::vector<std::uint8_t> own_data;
    std::uint8_t const* data = nullptr;
    std::uint64_t size = 0;
};

IntrusivePointer<SharedConstMemoryBlob> copy_into_shared_const_memory_blob(char const* data, std::size_t size);
IntrusivePointer<SharedConstMemoryBlob> wrap_shared_const_memory_blob(void const* data, std::size_t size);
}
