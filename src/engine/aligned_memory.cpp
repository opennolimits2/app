#include "engine/aligned_memory.hpp"

#include "engine/allege.hpp"
#include "engine/renderer.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

namespace engine {

namespace {

constexpr std::size_t MAGIC_OFFSET = 0x8;
constexpr std::size_t HEADER_SIZE = 0xc;
constexpr std::size_t PADDING_FIELD_SIZE = sizeof(std::uint16_t);

template <typename Value>
Value read_unaligned(std::byte const* position) {
    Value value;
    std::memcpy(&value, position, sizeof(Value));
    return value;
}

template <typename Value>
void write_unaligned(std::byte* position, Value value) {
    std::memcpy(position, &value, sizeof(Value));
}

std::byte* checked_header_end(void const* elements, char const* message) {
    auto const* const position = static_cast<std::byte const*>(elements);
    auto* const header_end = const_cast<std::byte*>(position - PADDING_FIELD_SIZE - read_unaligned<std::uint16_t>(position - PADDING_FIELD_SIZE));
    if (read_unaligned<std::uint16_t>(header_end - PADDING_FIELD_SIZE) != ALIGNED_MEMORY_MAGIC) {
        Tools::intern_error(message);
    }
    return header_end;
}

}

std::size_t aligned_element_count(void const* elements) {
    if (elements == nullptr) {
        return 0;
    }
    auto const* const header_end = checked_header_end(elements, "bad pointer in getAlignedMemoryElementCount");
    return read_unaligned<std::uint64_t>(header_end - (MAGIC_OFFSET + PADDING_FIELD_SIZE));
}

void free_aligned_elements(void* elements) {
    if (elements == nullptr) {
        return;
    }
    auto* const header_end = checked_header_end(elements, "bad pointer in freeAlignedMemory");
    ::operator delete[](header_end - (MAGIC_OFFSET + PADDING_FIELD_SIZE));
}

void* allocate_aligned_elements(std::uint32_t alignment, std::size_t element_size, std::size_t element_count) {
    if (element_size == 0 || element_count == 0) {
        return nullptr;
    }
    auto const alignment_slack = alignment > 1 ? std::size_t{alignment - 1} : 0;
    auto* const raw = static_cast<std::byte*>(::operator new[](element_count * element_size + alignment_slack + HEADER_SIZE));
    auto* elements = raw + HEADER_SIZE;
    std::uint32_t padding = 0;
    if (alignment >= 2) {
        auto const remainder = reinterpret_cast<std::uintptr_t>(elements) % alignment;
        if (remainder != 0) {
            padding = alignment - static_cast<std::uint32_t>(remainder);
            elements += padding & 0xffff;
        }
    }
    write_unaligned(elements - PADDING_FIELD_SIZE, static_cast<std::uint16_t>(padding));
    write_unaligned(raw, static_cast<std::uint64_t>(element_count));
    write_unaligned(raw + MAGIC_OFFSET, ALIGNED_MEMORY_MAGIC);
    return elements;
}

}
