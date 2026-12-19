#include "engine/allege.hpp"

#include "engine/runtime_exception.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace engine::Tools {

namespace {

constexpr auto STACK_BUFFER_SIZE = std::size_t{0x400};
constexpr auto FORMATTED_TEXT_OVERHEAD = std::size_t{0x24};
constexpr auto VECTOR_INDEX_BUFFER_SIZE = std::size_t{0x50};
char const allege_title[] = "Failed to allege";

}

void intern_allege(char const* expression, char const* file, std::int32_t line) {
    intern_allege_message(allege_title, expression, file, line);
}

void intern_error(char const* message) {
    std::string text = "Internal Error: ";
    text.append(message);
    throw_runtime_exception(text);
}

void intern_allege_message(char const* title, char const* message, char const* file, std::int32_t line) {
    auto const required = std::strlen(message) + std::strlen(title) + std::strlen(file) + FORMATTED_TEXT_OVERHEAD;
    std::array<char, STACK_BUFFER_SIZE> stack_buffer;
    std::unique_ptr<char[]> heap_buffer;
    auto* buffer = stack_buffer.data();
    auto size = stack_buffer.size();
    if (required > STACK_BUFFER_SIZE) {
        heap_buffer.reset(new char[required]);
        buffer = heap_buffer.get();
        size = required;
    }
    std::snprintf(buffer, size, "%s '%s' at %s(%d)", title, message, file, line);
    throw_runtime_exception(buffer);
}

void intern_allege_vector_index(std::size_t index, std::size_t size, char const* file, std::int32_t line) {
    std::array<char, VECTOR_INDEX_BUFFER_SIZE> buffer;
    std::snprintf(buffer.data(), buffer.size(), "Invalid vector index %zu (size=%zu)", index, size);
    intern_allege_message(allege_title, buffer.data(), file, line);
}

}
