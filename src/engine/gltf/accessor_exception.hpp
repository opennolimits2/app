#pragma once

#include "engine/text_format.hpp"

#include <exception>
#include <string>

namespace engine::gltf {
struct AccessorException : std::exception {
    explicit AccessorException(char const* text);
    explicit AccessorException(std::string&& text);
    char const* what() const noexcept override;

    std::string message;
};

[[noreturn]] inline void throw_accessor_exception(char const* text) {
    throw AccessorException(text);
}

template <typename... Arguments>
[[noreturn]] void throw_formatted_accessor_exception(char const* format, Arguments... arguments) {
    throw AccessorException(formatted_text(format, arguments...));
}
}
