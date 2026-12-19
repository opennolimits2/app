#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace engine {

inline std::filesystem::path utf8_path(std::string_view text) {
    return std::filesystem::path(std::u8string_view(reinterpret_cast<char8_t const*>(text.data()), text.size()));
}

inline std::string utf8_text(std::filesystem::path const& path) {
    auto const text = path.u8string();
    return std::string(text.begin(), text.end());
}

inline std::string generic_utf8_text(std::filesystem::path const& path) {
    auto const text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

inline bool platform_has_root_names() {
    static bool const has_root_names = std::filesystem::path("C:").has_root_name();
    return has_root_names;
}


}
