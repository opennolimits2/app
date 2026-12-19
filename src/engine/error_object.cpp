#include "engine/error_object.hpp"

#include "engine/invalid_format_error.hpp"
#include "engine/text_format.hpp"
#include "engine/unsupported_file_format_error.hpp"

#include <cstdarg>
#include <cstdint>
#include <string>

namespace engine {
void ErrorObject::set_path(FilePath const& file_path) {
    path.assign(file_path);
}

void ErrorObject::set_message(char const* text) {
    message.assign(text);
}

void ErrorObject::set_message_string(std::string const& text) {
    message = text;
}

char const* ErrorObject::what() const noexcept {
    return message.c_str();
}

void ErrorObject::format_error_message(char const* format, ...) {
    std::va_list arguments;
    va_start(arguments, format);
    format_text_arguments(message, format, arguments);
    va_end(arguments);
}

ErrorObjectReference create_unsupported_file_format_error(FilePath const& path, char const* text) {
    return created_error<UnsupportedFileFormatError>(path, text);
}

ErrorObjectReference create_invalid_format_error(FilePath const& path, char const* text, std::int32_t code) {
    return created_error<InvalidFormatError>(path, text, code);
}

}
