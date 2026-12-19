#pragma once

#include "engine/error_object.hpp"
#include "engine/html_parser.hpp"

#include <array>
#include <exception>
#include <string>

namespace engine {
struct HTMLParseException : std::exception {
    HTMLParseException(HTMLParser const& parser, char const* format, ...);
    char const* what() const noexcept override;

    std::array<char, 0x200> message{};
};
}
