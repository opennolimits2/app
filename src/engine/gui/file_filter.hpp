#pragma once

#include "engine/file_path.hpp"

#include <string>
#include <vector>

namespace engine::gui {
struct FileFilter {
    std::string description;
    std::vector<std::string> patterns;

    bool matches(FilePath const& path) const;
    static void parse(char const* filter_text, std::vector<FileFilter>& filters);
};
}
