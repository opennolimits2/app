#pragma once

#include <cstddef>
#include <cstdint>

namespace engine::Tools {

[[noreturn]] void intern_allege(char const* expression, char const* file, std::int32_t line);
[[noreturn]] void intern_allege_message(char const* title, char const* message, char const* file, std::int32_t line);
[[noreturn]] void intern_allege_vector_index(std::size_t index, std::size_t size, char const* file, std::int32_t line);
[[noreturn]] void intern_error(char const* message);

}

#define ASSERT(condition)                                                    \
    do {                                                                     \
        if (!(condition)) {                                                  \
            ::engine::Tools::intern_allege(#condition, __FILE__, __LINE__);    \
        }                                                                    \
    } while (false)

#define ASSERT_VECTOR_INDEX(index, size)                                                \
    do {                                                                               \
        if (!((index) < (size))) {                                                     \
            ::engine::Tools::intern_allege_vector_index(index, size, __FILE__, __LINE__); \
        }                                                                              \
    } while (false)
