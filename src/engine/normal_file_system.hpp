#pragma once

#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"

namespace engine {
struct NormalFileSystem : FileSystem {
    NormalFileSystem(FilePath const& root_directory, FilePath const& mount_directory);
    ~NormalFileSystem() override;
    bool is_available() const override;
    IntrusivePointer<File> open(FilePath const& path, bool case_insensitive) const override;
    FilePath const& root_path() const override;
    FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive) const override;
    bool remove_mount_point(FilePath& path, bool case_insensitive) const;

    FilePath root;
    FilePath mount_point;
};
}
