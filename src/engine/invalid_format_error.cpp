#include "engine/invalid_format_error.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"

#include <cstdint>
#include <string>

namespace engine {
InvalidFormatError::InvalidFormatError(FilePath const& file_path, char const* text, std::int32_t code) {
    if (file_path.text.empty()) {
        Tools::intern_error("UnsupportedFormatError with empty path");
    }
    path.assign(file_path);
    std::string path_text;
    file_path.get_text(path_text);
    format_error_message("%s: Invalid Format '%s' (Code: %d)", path_text.c_str(), text, code);
}
}
