#include "engine/intern/memory_file.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace engine::intern {

MemoryFile::MemoryFile(FilePath const& path, std::size_t reserved_size, std::vector<std::uint8_t>* source, bool adopt_source)
    : File(true, true), file_path(path) {
    data = adopt_source ? source : &own_data;
    if (adopt_source) {
        return;
    }
    if (source != nullptr && source != &own_data) {
        own_data.assign(source->begin(), source->end());
    }
    if (reserved_size != 0) {
        own_data.reserve(reserved_size);
    }
}

MemoryFile::~MemoryFile() = default;

FilePath const& MemoryFile::path() const {
    return file_path;
}

void MemoryFile::set_path(FilePath const& path) {
    file_path.assign(path);
}

std::int64_t MemoryFile::size() {
    return static_cast<std::int64_t>(data->size());
}

bool MemoryFile::get_modification_time(DateTime&) const {
    return false;
}

bool MemoryFile::open_for_reading() {
    if (opened_for_reading || opened_for_writing) {
        return false;
    }
    opened_for_reading = true;
    reached_end = false;
    position = 0;
    return true;
}

std::size_t MemoryFile::read(void* buffer, std::size_t size, std::size_t count) {
    if (!opened_for_reading) {
        return 0;
    }
    auto const requested = count * size;
    if (requested == 0) {
        return 0;
    }
    auto const stored = data->size();
    if (position + requested <= stored) {
        std::memcpy(buffer, data->data() + position, requested);
        position += requested;
        return count;
    }
    reached_end = true;
    if (stored <= position) {
        return 0;
    }
    auto const available = stored - position;
    std::memcpy(buffer, data->data() + position, available);
    position = data->size();
    return available / size;
}

bool MemoryFile::seek(std::int64_t offset, SeekOrigin origin) {
    if (!opened_for_reading && !opened_for_writing) {
        return false;
    }
    auto target = offset;
    if (origin == SeekOrigin::end) {
        target = static_cast<std::int64_t>(data->size()) + offset;
    } else if (origin != SeekOrigin::begin) {
        target = static_cast<std::int64_t>(position) + offset;
    }
    if (target < 0 || static_cast<std::uint64_t>(target) > data->size()) {
        return false;
    }
    position = static_cast<std::uint64_t>(target);
    return true;
}

std::int64_t MemoryFile::tell() const {
    return static_cast<std::int64_t>(position);
}

bool MemoryFile::end_of_file() const {
    return reached_end;
}

bool MemoryFile::is_opened_for_reading() const {
    return opened_for_reading;
}

bool MemoryFile::close() {
    if (!opened_for_reading && !opened_for_writing) {
        return false;
    }
    opened_for_writing = false;
    opened_for_reading = false;
    reached_end = false;
    position = 0;
    return true;
}

bool MemoryFile::exists() const {
    return true;
}

IntrusivePointer<File> MemoryFile::clone() const {
    return IntrusivePointer<File>{new MemoryFile(file_path, 0, nullptr, false)};
}

bool MemoryFile::open_for_writing() {
    if (opened_for_reading || opened_for_writing) {
        return false;
    }
    data->clear();
    opened_for_writing = true;
    position = 0;
    reached_end = false;
    return true;
}

bool MemoryFile::open_for_reading_and_writing(bool truncate) {
    if (opened_for_reading || opened_for_writing) {
        return false;
    }
    if (truncate) {
        data->clear();
    }
    opened_for_writing = true;
    opened_for_reading = true;
    position = 0;
    reached_end = false;
    return true;
}

bool MemoryFile::is_opened_for_writing() const {
    return opened_for_writing;
}

bool MemoryFile::is_opened_for_reading_and_writing() const {
    return opened_for_reading && opened_for_writing;
}

std::size_t MemoryFile::write(void const* buffer, std::size_t size, std::size_t count) {
    if (!opened_for_writing) {
        return 0;
    }
    auto const length = count * size;
    if (length == 0) {
        return 0;
    }
    auto const end = position + length;
    if (end > data->size()) {
        data->resize(end);
    }
    std::memcpy(data->data() + position, buffer, length);
    position += length;
    return count;
}

std::vector<std::uint8_t>* memory_file_data(File* file) {
    if (file == nullptr) {
        return nullptr;
    }
    auto* memory = dynamic_cast<MemoryFile*>(file);
    if (memory == nullptr) {
        return nullptr;
    }
    return memory->data;
}

IntrusivePointer<File> create_memory_file(FilePath const& path, std::size_t reserved_size, std::vector<std::uint8_t>* source, bool adopt_source) {
    return IntrusivePointer<File>{new MemoryFile(path, reserved_size, source, adopt_source)};
}

}

namespace engine::Tools {

IntrusivePointer<SharedConstMemoryBlob> copy_into_shared_const_memory_blob(char const* data, std::size_t size) {
    auto* blob = new SharedConstMemoryBlob();
    IntrusivePointer<SharedConstMemoryBlob> reference(blob);
    if (size != 0) {
        blob->own_data.assign(reinterpret_cast<std::uint8_t const*>(data), reinterpret_cast<std::uint8_t const*>(data) + size);
        blob->data = blob->own_data.data();
        blob->size = size;
    }
    return reference;
}

IntrusivePointer<SharedConstMemoryBlob> wrap_shared_const_memory_blob(void const* data, std::size_t size) {
    auto* blob = new SharedConstMemoryBlob();
    IntrusivePointer<SharedConstMemoryBlob> reference(blob);
    if (size != 0) {
        blob->data = static_cast<std::uint8_t const*>(data);
        blob->size = size;
    }
    return reference;
}

}
