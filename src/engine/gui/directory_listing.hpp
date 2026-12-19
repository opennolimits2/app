#pragma once

#include "engine/file_find.hpp"
#include "engine/file_path.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::gui {
struct DirectoryListing {
    std::vector<IntrusivePointer<FileFind>> directories;
    std::vector<IntrusivePointer<FileFind>> files;
    FilePath path;
    bool outdated = true;
    bool read_only = false;

    DirectoryListing() = default;
    DirectoryListing(DirectoryListing const&) = delete;
    DirectoryListing& operator=(DirectoryListing const&) = delete;
    ~DirectoryListing();
    std::size_t directory_count() const;
    FileFind* directory_at(std::size_t index) const;
    std::size_t file_count() const;
    FileFind* file_at(std::size_t index) const;
    bool can_go_up() const;
    bool is_read_only();
    void list();
    void set_path(FilePath const& directory);
    bool go_up();
    bool create_folder(FilePath& created_path);
    void set_path_or_current_directory(FilePath const& directory);
};
}
