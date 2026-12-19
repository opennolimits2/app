#include "engine/temp_memory.hpp"

#include "engine/aligned_memory.hpp"
#include "engine/mutex.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/temp_memory_block.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace engine {
template <std::size_t inline_capacity>
std::byte* AutoTempMemory<inline_capacity>::reserve(std::size_t size, std::size_t preserved) {
    if (capacity >= size) {
        return data;
    }
    auto* grown = static_cast<std::byte*>(::operator new(size));
    auto* previous = data;
    std::memcpy(grown, previous, preserved);
    if (previous != inline_storage.data()) {
        ::operator delete(previous);
    }
    data = grown;
    capacity = size;
    return grown;
}

template <std::size_t inline_capacity>
AutoTempMemory<inline_capacity>::~AutoTempMemory() {
    if (data != inline_storage.data()) {
        ::operator delete(data);
    }
}

template struct AutoTempMemory<128>;
template struct AutoTempMemory<260>;
template struct AutoTempMemory<2048>;

namespace {
constexpr std::int32_t TEMP_MEMORY_LOCK_SPIN_COUNT = 4000;
constexpr std::size_t ALIGNED_MEMORY_SIZE_OFFSET = 0x0;
constexpr std::size_t ALIGNED_MEMORY_MAGIC_OFFSET = 0x8;
constexpr std::size_t ALIGNED_MEMORY_HEADER_SIZE = 0xc;
constexpr std::uintptr_t ALIGNMENT = 0x10;

struct TempMemoryAcquisition {
    Mutex& mutex;

    explicit TempMemoryAcquisition(Mutex& acquired) : mutex(acquired) {
        mutex.acquire();
    }

    TempMemoryAcquisition(TempMemoryAcquisition const&) = delete;
    TempMemoryAcquisition& operator=(TempMemoryAcquisition const&) = delete;

    ~TempMemoryAcquisition() {
        mutex.release();
    }
};

template <typename Value>
void write_unaligned(std::byte* position, Value value) {
    std::memcpy(position, &value, sizeof(Value));
}

void free_block_buffer(TempMemoryBlock& block) {
    free_aligned_elements(block.buffer);
    block.buffer = nullptr;
    block.size = 0;
}

std::byte* allocate_block_buffer(TempMemoryBlock& block, std::size_t size) {
    auto* const raw = static_cast<std::byte*>(::operator new[](size + 0x1b));
    auto* const unaligned = raw + ALIGNED_MEMORY_HEADER_SIZE;
    auto const misalignment = reinterpret_cast<std::uintptr_t>(unaligned) & (ALIGNMENT - 1);
    auto const padding = misalignment == 0 ? 0 : ALIGNMENT - misalignment;
    auto* const aligned = unaligned + padding;
    write_unaligned(aligned - sizeof(std::uint16_t), static_cast<std::uint16_t>(padding));
    write_unaligned(raw + ALIGNED_MEMORY_SIZE_OFFSET, static_cast<std::uint64_t>(size));
    write_unaligned(raw + ALIGNED_MEMORY_MAGIC_OFFSET, ALIGNED_MEMORY_MAGIC);
    block.buffer = aligned;
    block.size = size;
    return aligned;
}

TempMemoryBlock* best_free_block(std::size_t size, TempMemoryBlock*& first_free) {
    TempMemoryBlock* best = nullptr;
    auto best_slack = ~std::size_t{0};
    for (auto* block = &temp_memory_blocks(); block != nullptr; block = block->next) {
        if (block->in_use) {
            continue;
        }
        if (first_free == nullptr) {
            first_free = block;
        }
        if (block->size < size) {
            continue;
        }
        auto const slack = block->size - size;
        if (best != nullptr && slack >= best_slack) {
            continue;
        }
        best = block;
        best_slack = slack;
        if (slack == 0) {
            return best;
        }
    }
    return best;
}

TempMemoryBlock* prepended_block() {
    auto* const block = static_cast<TempMemoryBlock*>(::operator new(sizeof(TempMemoryBlock)));
    block->buffer = nullptr;
    block->size = 0;
    block->in_use = false;
    auto& head = temp_memory_blocks();
    block->next = head.next;
    head.next = block;
    return block;
}
}

void* allocate_aligned_memory(std::size_t size) {
    if (size == 0) {
        return nullptr;
    }
    TempMemoryAcquisition const acquisition(temp_memory_lock());
    TempMemoryBlock* first_free = nullptr;
    if (auto* const best = best_free_block(size, first_free); best != nullptr) {
        best->in_use = true;
        return best->buffer;
    }
    if (first_free == nullptr) {
        first_free = prepended_block();
    }
    auto* buffer = first_free->buffer;
    if (first_free->size < size) {
        if (first_free->buffer != nullptr) {
            free_block_buffer(*first_free);
        }
        buffer = allocate_block_buffer(*first_free, size);
    }
    first_free->in_use = true;
    if (buffer == nullptr) {
        throw std::bad_alloc();
    }
    return buffer;
}

void release_unused_aligned_memory() {
    TempMemoryAcquisition const acquisition(temp_memory_lock());
    std::size_t retained = 0;
    for (auto* block = &temp_memory_blocks(); block != nullptr; block = block->next) {
        if (block->in_use) {
            retained += block->size;
            continue;
        }
        if (block->buffer == nullptr || block->size == 0) {
            continue;
        }
        if (block->size <= 0x40000) {
            retained += block->size;
            if (retained <= 0x200000) {
                continue;
            }
            retained -= block->size;
        }
        free_block_buffer(*block);
    }
}

void free_aligned_memory(void* memory) {
    if (memory == nullptr) {
        return;
    }
    {
        TempMemoryAcquisition const acquisition(temp_memory_lock());
        for (auto* block = &temp_memory_blocks(); block != nullptr; block = block->next) {
            if (block->buffer == memory) {
                block->in_use = false;
                return;
            }
        }
    }
    throw_runtime_exception("invalid freeTempMemory");
}

std::uint64_t aligned_memory_total() {
    TempMemoryAcquisition const acquisition(temp_memory_lock());
    std::uint64_t total = 0;
    for (auto* block = &temp_memory_blocks(); block != nullptr; block = block->next) {
        total = block->size + total;
    }
    return total;
}

TempMemoryBlock& temp_memory_blocks() {
    struct Blocks {
        TempMemoryBlock first;

        ~Blocks() {
            release(first);
        }

        static void release(TempMemoryBlock& block) {
            if (block.buffer != nullptr) {
                free_aligned_elements(block.buffer);
                block.buffer = nullptr;
                block.size = 0;
            }
            auto* next = block.next;
            while (next != nullptr) {
                auto* const current = next;
                next = current->next;
                current->next = nullptr;
                release(*current);
                ::operator delete(current);
            }
        }
    };
    static Blocks blocks;
    return blocks.first;
}

Mutex& temp_memory_lock() {
    static Mutex lock(TEMP_MEMORY_LOCK_SPIN_COUNT);
    return lock;
}
}
