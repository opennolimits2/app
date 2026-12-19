#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>
#include <zlib.h>

namespace engine::zipfile {
struct FileFromZip : File {
    FileFromZip(File* base, bool case_sensitive_lookup, FilePath const& path, FileInfo const& entry);
    ~FileFromZip() override;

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

    IntrusivePointer<File> base_file;
    z_stream stream;
    std::vector<char> name_buffer;
    FilePath file_path;
    std::vector<std::uint8_t> input_buffer;
    std::uint64_t remaining_compressed_size = 0;
    std::uint64_t remaining_uncompressed_size = 0;
    FileInfo info;
    bool opened = false;
    bool stored = false;
    bool valid = false;
    bool end_reached = false;
    bool case_sensitive = false;

    bool seek_to_data();
    bool rewind();
};
}
