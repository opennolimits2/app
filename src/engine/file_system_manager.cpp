#include "engine/file_system_manager.hpp"

#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/normal_file_system.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace engine {
bool FileSystemManager::resolve_once(FilePath& path) const {
    for (auto system = file_systems.end(); system != file_systems.begin();) {
        --system;
        if ((*system)->resolve_alias(path, case_insensitive)) {
            return true;
        }
    }
    return false;
}

void FileSystemManager::collect_package_paths(FilePath const& directory, std::string const& pattern, std::vector<FilePath>& paths) const {
    auto found = System::find_files(directory, pattern.c_str(), case_insensitive);
    for (auto* entry = found.get(); entry != nullptr; entry = found.get()) {
        FilePath entry_path;
        entry_path.text = entry->path;
        FilePath stem(entry_path);
        FilePath other;
        stem.remove_extension();
        auto inserted = false;
        for (std::size_t index = 0; index < paths.size(); ++index) {
            other.assign(paths[index]);
            other.remove_extension();
            auto const difference = case_insensitive ? stem.compare_case_insensitive(other) : stem.compare_case_sensitive(other);
            if (difference < 0) {
                paths.insert(paths.begin() + static_cast<std::ptrdiff_t>(index), entry_path);
                inserted = true;
                break;
            }
        }
        if (!inserted) {
            paths.push_back(entry_path);
        }
        found = entry->get_next();
    }
}

FileSystemManager::FileSystemManager(bool case_insensitive_names) : case_insensitive(case_insensitive_names) {}

FileSystemManager::~FileSystemManager() = default;

bool FileSystemManager::add_normal_file_system(char const* name, FilePath const& root, FilePath const& mount_point) {
    FileSystemReference system(new NormalFileSystem(root, mount_point));
    auto const available = system->is_available();
    if (!available) {
        return available;
    }
    system->set_name(name);
    file_systems.push_back(std::move(system));
    return available;
}

void FileSystemManager::add_file_system(FileSystem* system, bool append) {
    if (append) {
        file_systems.push_back(FileSystemReference::retained(system));
    } else {
        file_systems.insert(file_systems.begin(), FileSystemReference::retained(system));
    }
}

void FileSystemManager::remove_file_system(FileSystem const* system) {
    for (auto index = file_systems.size(); index > 0; --index) {
        auto const position = file_systems.begin() + static_cast<std::ptrdiff_t>(index - 1);
        if (position->get() != system) {
            continue;
        }
        file_systems.erase(position);
    }
}

FileSystemReference FileSystemManager::file_system_at(std::size_t index) const {
    return file_systems[index];
}

FileSystemManager& FileSystemManager::instance() {
    return *instance_slot();
}

std::unique_ptr<FileSystemManager>& FileSystemManager::instance_slot() {
    static std::unique_ptr<FileSystemManager> instance;
    return instance;
}
}
