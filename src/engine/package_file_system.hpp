#pragma once

#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"

#include <cstdint>

namespace engine {
struct PackageFileSystem : FileSystem {
    virtual std::int64_t file_count() = 0;
    virtual IntrusivePointer<File> open_file_at(std::int64_t index) = 0;
};
}
