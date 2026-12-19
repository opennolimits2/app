#include "engine/collada/scene_conversion.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/string_tools.hpp"

#include <cstddef>
#include <string>

namespace engine::collada {
namespace {
constexpr std::size_t FILE_SCHEME_LENGTH = 7;
}

void decode_url_text(std::string& text) {
    auto position = text.find("%20");
    while (position != std::string::npos) {
        text.erase(position, 2);
        text[position] = ' ';
        position = text.find("%20");
    }
    position = text.find("&amp;");
    while (position != std::string::npos) {
        text.erase(position, 4);
        text[position] = '&';
        position = text.find("&amp;");
    }
}

bool resolve_image_location(std::string const& location, FilePath& result, bool name_only, ModelLoader const* loader) {
    auto const* const text = location.c_str();
    auto const size = location.size();
    if (!starts_with(text, "file://")) {
        if (text[0] == '/' || text[0] == '\\') {
            return false;
        }
        std::string converted;
        converted.reserve(size);
        for (auto const* character = text; *character != 0; ++character) {
            converted.push_back(*character == '\\' ? '/' : *character);
        }
        decode_url_text(converted);
        result.set_text(converted.c_str());
        return true;
    }
    if (size >= 3 && text[8] == ':' && text[9] == '\\') {
        std::string converted;
        converted.reserve(size + 1);
        converted.append("/");
        for (auto index = FILE_SCHEME_LENGTH; index < size; ++index) {
            converted.push_back(text[index] == '\\' ? '/' : text[index]);
        }
        FilePath path;
        decode_url_text(converted);
        path.set_text(converted.c_str());
        if (name_only) {
            path.get_file_name(result.text);
        } else {
            result.assign(path);
        }
        log_model_loader_message(loader, "Detected 3DSMax quirk absolute Windows path: %s", result.text.c_str());
        return true;
    }
    if (text[FILE_SCHEME_LENGTH] != '/') {
        return false;
    }
    FilePath path;
    std::string converted(text + FILE_SCHEME_LENGTH);
    decode_url_text(converted);
    path.set_text(converted.c_str());
    if (name_only) {
        path.get_file_name(result.text);
    } else {
        result.assign(path);
    }
    if (loader->verbose) {
        log_model_loader_message(loader, "Detected absolute path: %s", result.text.c_str());
    }
    return true;
}

}
