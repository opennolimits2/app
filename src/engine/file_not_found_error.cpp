#include "engine/file_not_found_error.hpp"

#include "engine/allege.hpp"
#include "engine/error_object.hpp"

#include <string>

namespace engine {
FileNotFoundError::FileNotFoundError(FilePath const& file_path) {
    if (file_path.text.empty()) {
        Tools::intern_error("FileNotFoundError with empty path");
    }
    path.assign(file_path);
    std::string path_text;
    file_path.get_text(path_text);
    format_error_message("%s: File not found", path_text.c_str());
}
}
