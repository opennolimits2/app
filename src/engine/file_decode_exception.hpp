#pragma once

#include <exception>
#include <string>

namespace engine {
struct FileDecodeException : std::exception {
    std::string message;

    explicit FileDecodeException(char const* text);
    explicit FileDecodeException(std::string&& text);
    ~FileDecodeException() override = default;
    char const* what() const noexcept override;
};
}
