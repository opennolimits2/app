#pragma once

#include "engine/file.hpp"
#include "engine/zipfile/zip_file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_path.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/file_system_alias_order.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace engine {
using FileSystemAliases = std::map<FilePath, FilePath, FileSystemAliasOrder>;

struct FileSystem : RefObject {
    FileSystem();
    ~FileSystem() override;
    virtual bool is_available() const = 0;
    virtual void add_alias(FilePath const& alias, FilePath const& target, bool case_insensitive);
    virtual bool resolve_alias(FilePath& path, bool case_insensitive) const;
    virtual IntrusivePointer<File> open(FilePath const& path, bool case_insensitive) const = 0;
    virtual void set_name(char const* text);
    virtual std::string const& get_name() const;
    virtual FilePath const& root_path() const = 0;
    virtual FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive) const = 0;

    std::string name;
    FileSystemAliases aliases;
};

using FileSystemReference = IntrusivePointer<FileSystem>;

FilePath& application_directory();
FilePath& executable_directory();
char* set_c_locale();
IntrusivePointer<File> open_file(FilePath const& path);
IntrusivePointer<File> open_normal_file(FilePath const& path);
FileFindReference find_files(FilePath const& directory, char const* pattern, bool case_insensitive);
}
