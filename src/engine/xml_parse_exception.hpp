#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/vector.hpp"
#include "engine/xml_parser.hpp"

#include <array>
#include <exception>
#include <string>

namespace engine {
struct XMLParser;

struct XMLParseException : std::exception {
    XMLParseException(XMLParser const& parser, char const* format, ...);
    char const* what() const noexcept override;

    std::array<char, 0x200> message{};
};
}
