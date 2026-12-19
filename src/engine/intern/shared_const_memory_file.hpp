#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/shared_const_memory_blob.hpp"

#include <cstddef>
#include <cstdint>

namespace engine::intern {
struct SharedConstMemoryFile : File {
    SharedConstMemoryFile(Tools::SharedConstMemoryBlob* shared_blob, FilePath const& path);
    ~SharedConstMemoryFile() override;
    static IntrusivePointer<File> create(Tools::SharedConstMemoryBlob* shared_blob, FilePath const& path);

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

    FilePath file_path;
    IntrusivePointer<Tools::SharedConstMemoryBlob> blob;
    std::uint8_t const* data = nullptr;
    std::uint64_t data_size = 0;
    std::uint64_t position = 0;
    bool reached_end = false;
    bool opened = false;
};
}
