#include "engine/zip_file_system.hpp"

#include "engine/file_path.hpp"
#include "engine/mutex_scope.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <set>

namespace engine {
ZipFileSystem::ZipFileSystem(File* archive) {
    zip_file.open(archive, true);
}

ZipFileSystem::~ZipFileSystem() {
    zip_file.close();
}

bool ZipFileSystem::is_available() const {
    return zip_file.valid;
}

IntrusivePointer<File> ZipFileSystem::open(FilePath const& path, bool case_insensitive) const {
    MutexScope const scope(mutex);
    return zip_file.open_file(path, !case_insensitive);
}

std::int64_t ZipFileSystem::file_count() {
    MutexScope const scope(mutex);
    return zip_file.file_count();
}

IntrusivePointer<File> ZipFileSystem::open_file_at(std::int64_t index) {
    MutexScope const scope(mutex);
    return zip_file.open_file_at(index);
}

FilePath const& ZipFileSystem::root_path() const {
    return zip_file.path;
}
}
