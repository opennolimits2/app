#include "engine/gui/gui_default_paths.hpp"

#include "engine/allege.hpp"
#include "engine/file_system.hpp"

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace engine::gui {

void GuiDefaultPaths::set_default_path(std::string_view name, FilePath const& path) {
    if (name.empty()) {
        return;
    }
    ASSERT(default_paths.size() < std::size_t(INT32_MAX - 1));
    std::string key(name);
    auto const position = default_paths.try_emplace(std::move(key)).first;
    position->second.assign(path);
}

void GuiDefaultPaths::remember_default_path(std::string_view name, FilePath const& path) {
    if (name.empty() || path.text.empty()) {
        return;
    }
    set_default_path(name, path);
}

void GuiDefaultPaths::set_default_path_if_absent(std::string_view name, FilePath const& path) {
    if (name.empty() || path.text.empty() || contains(name)) {
        return;
    }
    set_default_path(name, path);
}

bool GuiDefaultPaths::contains(std::string_view name) const {
    return !name.empty() && default_paths.contains(name);
}

bool GuiDefaultPaths::get_default_path(char const* name, FilePath& path) const {
    auto const position = default_paths.find(name);
    if (position == default_paths.end()) {
        path.assign(application_directory());
        return false;
    }
    path.assign(position->second);
    return true;
}

std::size_t GuiDefaultPaths::count() const {
    return default_paths.size();
}

void GuiDefaultPaths::entry_at(std::size_t index, std::string* name, FilePath* path) const {
    ASSERT_VECTOR_INDEX(index, default_paths.size());
    auto const position = std::next(default_paths.begin(), static_cast<std::ptrdiff_t>(index));
    *name = position->first;
    path->assign(position->second);
}

GuiDefaultPaths& GuiDefaultPaths::instance() {
    static GuiDefaultPaths paths;
    return paths;
}

}
