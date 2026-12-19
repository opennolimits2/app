#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/shared_const_memory_blob.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::intern {
struct MemoryFile : File {
    MemoryFile(FilePath const& path, std::size_t reserved_size, std::vector<std::uint8_t>* source, bool adopt_source);
    ~MemoryFile() override;

    FilePath const& path() const override;
    void set_path(FilePath const& path) override;
    std::int64_t size() override;
    bool get_modification_time(DateTime& time) const override;
    bool open_for_reading() override;
    std::size_t read(void* buffer, std::size_t size, std::size_t count) override;
    bool seek(std::int64_t offset, SeekOrigin origin) override;
    std::int64_t tell() const override;
    bool end_of_file() const override;
    bool is_opened_for_reading() const override;
    bool close() override;
    bool exists() const override;
    IntrusivePointer<File> clone() const override;
    bool open_for_writing() override;
    bool open_for_reading_and_writing(bool truncate) override;
    bool is_opened_for_writing() const override;
    bool is_opened_for_reading_and_writing() const override;
    std::size_t write(void const* buffer, std::size_t size, std::size_t count) override;

    FilePath file_path;
    std::vector<std::uint8_t> own_data;
    std::vector<std::uint8_t>* data = nullptr;
    std::uint64_t position = 0;
    bool opened_for_writing = false;
    bool opened_for_reading = false;
    bool reached_end = false;
};

std::vector<std::uint8_t>* memory_file_data(File* file);
IntrusivePointer<File> create_memory_file(FilePath const& path, std::size_t reserved_size, std::vector<std::uint8_t>* source, bool adopt_source);
}
