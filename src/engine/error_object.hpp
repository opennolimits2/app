#pragma once

#include "engine/file_path.hpp"

#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>

namespace engine {
struct ErrorObject : std::exception {
    std::string message;
    FilePath path;

    ~ErrorObject() override = default;
    char const* what() const noexcept override;
    void set_path(FilePath const& file_path);
    void set_message(char const* text);
    void set_message_string(std::string const& text);
    void format_error_message(char const* format, ...);
};

struct XMLErrorObject : ErrorObject {};

struct HTMLErrorObject : ErrorObject {};

using ErrorObjectReference = std::unique_ptr<ErrorObject>;

template <typename Error, typename... Arguments>
ErrorObjectReference created_error(Arguments const&... arguments) {
    return std::make_unique<Error>(arguments...);
}

ErrorObjectReference create_unsupported_file_format_error(FilePath const& path, char const* text);
ErrorObjectReference create_invalid_format_error(FilePath const& path, char const* text, std::int32_t code);

inline ErrorObject* new_xml_error(FilePath const& path) {
    auto* error = new XMLErrorObject;
    error->set_path(path);
    return error;
}
}
