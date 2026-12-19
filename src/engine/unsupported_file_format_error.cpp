#include "engine/unsupported_file_format_error.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"

#include <string>

namespace engine {
UnsupportedFileFormatError::UnsupportedFileFormatError(FilePath const& file_path, char const* text) {
    if (file_path.text.empty()) {
        Tools::intern_error("UnsupportedFileFormatError with empty path");
    }
    path.assign(file_path);
    std::string path_text;
    std::string extension;
    file_path.get_text(path_text);
    file_path.get_extension(extension);
    if (text == nullptr) {
        format_error_message("%s: Unsupported file format: %s", path_text.c_str(), extension.c_str());
        return;
    }
    format_error_message("%s: %s: %s", path_text.c_str(), text, extension.c_str());
}
}
