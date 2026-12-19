#include "nolimits/editor_scenery_commands.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

struct FileFormat {
    std::uint32_t bit;
    char const* description;
    char const* extension;
};

constexpr FileFormat FILE_FORMATS[] = {
    {0x10, "Collada", ".dae"},
    {0x40, "glTF (Text)", ".gltf"},
    {0x80, "glTF (Binary)", ".glb"},
    {0x20, "Wavefront OBJ", ".obj"},
    {0x2, "3D-Studio", ".3ds"},
    {0x4, "Lightwave 6.0 Model", ".lwo"},
    {0x8, "Lightwave 6.0 Scene", ".lws"},
};

void append_supported_models(std::string& result, std::vector<std::pair<std::string, std::string>> const& entries) {
    result.append("All supported 3D model files|");
    if (entries.empty()) {
        result.push_back('|');
        return;
    }
    result.push_back('*');
    result.append(entries.front().second);
    for (std::size_t index = 1; index < entries.size(); ++index) {
        result.push_back(';');
        result.push_back('*');
        result.append(entries[index].second);
    }
    result.push_back('|');
}

}

std::string scene_object_file_filter(std::int32_t const* formats) {
    std::string result;
    std::vector<std::pair<std::string, std::string>> entries;
    auto const nolimits_format = (static_cast<std::uint32_t>(*formats) & 1) != 0;
    if (nolimits_format) {
        entries.emplace_back("NoLimits 2 Scene Object", ".nl2sco");
    }
    for (auto const& format : FILE_FORMATS) {
        if ((static_cast<std::uint32_t>(*formats) & format.bit) != 0) {
            entries.emplace_back(format.description, format.extension);
        }
    }
    if (entries.size() >= 2 && !nolimits_format) {
        append_supported_models(result, entries);
    }
    for (auto const& entry : entries) {
        result.append(entry.first);
        result.append(" (*");
        result.append(entry.second);
        result.append(")|*");
        result.append(entry.second);
        result.push_back('|');
    }
    if (entries.size() >= 2 && nolimits_format) {
        append_supported_models(result, entries);
    }
    result.push_back('|');
    return result;
}

}
