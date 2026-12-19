#include "engine/object_file_data.hpp"

#include "engine/unicode.hpp"
#include "engine/utf8_path.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <cstddef>
#include <string>

namespace engine {

namespace {

bool is_ascii_letter(char character) {
    return (character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z');
}

void replace_forward_slashes(std::string& text) {
    for (std::size_t index = 0; index != text.size(); ++index) {
        if (text[index] == '/') {
            text[index] = '\\';
        }
    }
}

}

void resolve_object_file_texture_path(FilePath& result, FilePath const& directory, std::string const& text) {
    result.clear();
    std::string converted;
    if (text.empty()) {
        return;
    }
    if (is_valid_utf8(text.c_str())) {
        converted = text;
    } else {
        zipfile::convert_latin1_to_utf8(text.c_str(), converted);
    }
    for (std::size_t index = 0; index != converted.size(); ++index) {
        if (converted[index] == '\\') {
            converted[index] = '/';
        }
    }
    auto const size = converted.size();
    if (converted[0] == '/') {
        result.set_text(converted.c_str());
        return;
    }
    if (size >= 3) {
        if (converted[1] == ':' && converted[2] == '/' && is_ascii_letter(converted[0])) {
            replace_forward_slashes(converted);
            result.set_native_text(utf8_path(converted));
            return;
        }
        if (converted[0] == '/' && converted[1] == '/') {
            replace_forward_slashes(converted);
            result.set_native_text(utf8_path(converted));
            return;
        }
    }
    FilePath relative;
    relative.set_text(converted.c_str());
    if (relative.text[0] == '/' || relative.protocol_separator() != -1) {
        result.assign(relative);
        return;
    }
    result.assign(directory);
    result.append_path(relative);
}

}
