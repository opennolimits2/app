#pragma once

#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/package_file_system.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <cstdint>

namespace engine {
struct ZipFileSystem : PackageFileSystem {
    explicit ZipFileSystem(File* archive);
    ~ZipFileSystem() override;
    bool is_available() const override;
    IntrusivePointer<File> open(FilePath const& path, bool case_insensitive) const override;
    FilePath const& root_path() const override;
    FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive) const override;
    std::int64_t file_count() override;
    IntrusivePointer<File> open_file_at(std::int64_t index) override;

    mutable Mutex mutex;
    mutable zipfile::ZipFile zip_file;
};
}
