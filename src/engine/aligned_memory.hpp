#pragma once

#include <cstddef>
#include <cstdint>

namespace engine {

void* allocate_aligned_memory(std::size_t size);
void free_aligned_memory(void* memory);
std::uint64_t aligned_memory_total();
std::size_t aligned_element_count(void const* elements);
void free_aligned_elements(void* elements);
void* allocate_aligned_elements(std::uint32_t alignment, std::size_t element_size, std::size_t element_count);

struct AlignedBuffer {
    std::uint8_t* data = nullptr;

    AlignedBuffer() = default;
    AlignedBuffer(AlignedBuffer const&) = delete;
    AlignedBuffer& operator=(AlignedBuffer const&) = delete;

    ~AlignedBuffer() {
        if (data != nullptr) {
            free_aligned_memory(data);
        }
    }
};

constexpr std::uint16_t ALIGNED_MEMORY_MAGIC = 0x573c;

}
