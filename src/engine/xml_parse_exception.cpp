#include "engine/xml_parse_exception.hpp"

#include "engine/error_object.hpp"
#include "engine/file_system.hpp"
#include "engine/xml.hpp"
#include "engine/xml_parser.hpp"

#include <array>
#include <cstdarg>
#include <cstdio>
#include <string>

namespace engine {
char const* XMLParseException::what() const noexcept {
    return message.data();
}

XMLParseException::XMLParseException(XMLParser const& parser, char const* format, ...) {
    std::array<char, 0x100> text{};
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(text.data(), text.size(), format, arguments);
    va_end(arguments);
    auto const* function = parser.function_names.empty() ? "(none)" : parser.function_names.back().name;
    std::snprintf(message.data(), message.size(), "XMLParseException in line %d: \"%s\" in function: %s", parser.line, text.data(), function);
}
}
