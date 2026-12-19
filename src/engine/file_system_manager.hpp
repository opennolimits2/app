#pragma once

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"

#include <cstddef>
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

namespace engine {
struct FileSystemManager {
    Mutex mutex;
    std::vector<FileSystemReference> file_systems;
    bool case_insensitive = false;

    explicit FileSystemManager(bool case_insensitive_names);
    FileSystemManager(FileSystemManager const&) = delete;
    FileSystemManager& operator=(FileSystemManager const&) = delete;
    ~FileSystemManager();
    bool add_normal_file_system(char const* name, FilePath const& root, FilePath const& mount_point);
    void add_packages(char const* name, FilePath const& directory, std::initializer_list<char const*> patterns, bool report_corrupted);
    void add_file_system(FileSystem* system, bool append);
    void remove_file_system(FileSystem const* system);
    FileSystemReference file_system_at(std::size_t index) const;
    IntrusivePointer<File> open_file(FilePath const& path) const;

    static FileSystemManager& instance();
    static std::unique_ptr<FileSystemManager>& instance_slot();
    void collect_package_paths(FilePath const& directory, std::string const& pattern, std::vector<FilePath>& paths) const;
    bool resolve_once(FilePath& path) const;
};
}
