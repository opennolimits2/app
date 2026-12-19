#include "engine/normal_file_system.hpp"

#include "engine/file_path.hpp"
#include "engine/system.hpp"

namespace engine {
NormalFileSystem::NormalFileSystem(FilePath const& root_directory, FilePath const& mount_directory) : root(root_directory), mount_point(mount_directory) {
}

NormalFileSystem::~NormalFileSystem() = default;

bool NormalFileSystem::is_available() const {
    FilePath current;
    System::get_current_directory(current);
    auto const changed = System::change_directory(root);
    System::change_directory(current);
    return changed;
}

FilePath const& NormalFileSystem::root_path() const {
    return root;
}

bool NormalFileSystem::remove_mount_point(FilePath& path, bool case_insensitive) const {
    auto const depth = mount_point.component_count();
    if (depth == 0) {
        return true;
    }
    FilePath leading;
    path.get_components(0, depth, leading.text);
    auto const difference = case_insensitive ? leading.compare_case_insensitive(mount_point) : leading.compare_case_sensitive(mount_point);
    if (difference != 0) {
        return false;
    }
    path.get_components(depth, path.component_count() - depth, path.text);
    return true;
}
}
