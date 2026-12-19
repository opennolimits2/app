#pragma once

#include "engine/file_path.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace engine::gui {
struct GuiDefaultPaths {
    std::map<std::string, FilePath, std::less<>> default_paths;

    void set_default_path(std::string_view name, FilePath const& path);
    void remember_default_path(std::string_view name, FilePath const& path);
    void set_default_path_if_absent(std::string_view name, FilePath const& path);
    bool contains(std::string_view name) const;
    bool get_default_path(char const* name, FilePath& path) const;
    std::size_t count() const;
    void entry_at(std::size_t index, std::string* name, FilePath* path) const;
    static GuiDefaultPaths& instance();
};
}
