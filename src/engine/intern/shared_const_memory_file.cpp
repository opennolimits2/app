#include "engine/intern/shared_const_memory_file.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine::intern {
SharedConstMemoryFile::SharedConstMemoryFile(Tools::SharedConstMemoryBlob* shared_blob, FilePath const& path)
    : File(false, false), file_path(path), blob(IntrusivePointer<Tools::SharedConstMemoryBlob>::retained(shared_blob)) {
    if (shared_blob == nullptr) {
        return;
    }
    data = shared_blob->data;
    data_size = shared_blob->size;
}

SharedConstMemoryFile::~SharedConstMemoryFile() = default;

FilePath const& SharedConstMemoryFile::path() const {
    return file_path;
}

void SharedConstMemoryFile::set_path(FilePath const& path) {
    file_path.assign(path);
}

std::int64_t SharedConstMemoryFile::size() {
    return static_cast<std::int64_t>(data_size);
}

bool SharedConstMemoryFile::get_modification_time(DateTime&) const {
    return false;
}

bool SharedConstMemoryFile::open_for_reading() {
    opened = true;
    position = 0;
    return true;
}

std::size_t SharedConstMemoryFile::read(void* buffer, std::size_t size, std::size_t count) {
    if (size == 0 || count == 0) {
        return 0;
    }
    auto const requested = count * size;
    auto const available = data_size - position;
    if (requested <= available) {
        std::memcpy(buffer, data + position, requested);
        position += requested;
        return count;
    }
    auto const items = available / size;
    std::memcpy(buffer, data + position, items * size);
    position = data_size;
    reached_end = true;
    return items;
}

bool SharedConstMemoryFile::seek(std::int64_t offset, SeekOrigin origin) {
    auto target = offset;
    if (origin == SeekOrigin::end) {
        target = static_cast<std::int64_t>(data_size) + offset;
    } else if (origin == SeekOrigin::current) {
        target = static_cast<std::int64_t>(position) + offset;
    } else if (origin != SeekOrigin::begin) {
        return false;
    }
    if (target < 0 || static_cast<std::uint64_t>(target) > data_size) {
        return false;
    }
    position = static_cast<std::uint64_t>(target);
    return true;
}

std::int64_t SharedConstMemoryFile::tell() const {
    return static_cast<std::int64_t>(position);
}

bool SharedConstMemoryFile::end_of_file() const {
    return reached_end;
}

bool SharedConstMemoryFile::is_opened_for_reading() const {
    return opened;
}

bool SharedConstMemoryFile::close() {
    opened = false;
    return true;
}

bool SharedConstMemoryFile::exists() const {
    return true;
}

IntrusivePointer<File> SharedConstMemoryFile::clone() const {
    return IntrusivePointer<File>{new SharedConstMemoryFile(blob.get(), file_path)};
}

IntrusivePointer<File> SharedConstMemoryFile::create(Tools::SharedConstMemoryBlob* shared_blob, FilePath const& path) {
    if (shared_blob == nullptr) {
        return {};
    }
    return IntrusivePointer<File>{new SharedConstMemoryFile(shared_blob, path)};
}
}
