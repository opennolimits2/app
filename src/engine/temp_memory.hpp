#pragma once

#include <array>
#include <cstddef>

namespace engine {

struct TempMemory {
    virtual ~TempMemory() = default;
    virtual std::byte* reserve(std::size_t size, std::size_t preserved) = 0;
};

template <std::size_t inline_capacity>
struct AutoTempMemory : TempMemory {
    AutoTempMemory() = default;
    AutoTempMemory(AutoTempMemory const&) = delete;
    AutoTempMemory& operator=(AutoTempMemory const&) = delete;
    ~AutoTempMemory() override;
    std::byte* reserve(std::size_t size, std::size_t preserved) override;

    std::array<std::byte, inline_capacity> inline_storage;
    std::byte* data = inline_storage.data();
    std::size_t capacity = inline_capacity;
};

extern template struct AutoTempMemory<128>;
extern template struct AutoTempMemory<260>;
extern template struct AutoTempMemory<2048>;

void release_unused_aligned_memory();

}
