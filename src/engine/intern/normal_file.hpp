#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace engine::intern {
struct NormalFile : File {
    NormalFile(FilePath const& path, FilePath const& system_path, bool buffered_access);
    NormalFile(std::FILE*& adopted_handle, bool reading, bool writing, bool remove_on_close, FilePath const& path, bool buffered_access);
    ~NormalFile() override;

    FilePath const& path() const override;
    void set_path(FilePath const& path) override;
    std::int64_t size() override;
    bool get_modification_time(DateTime& time) const override;
    bool open_for_reading() override;
    std::size_t read(void* buffer, std::size_t size, std::size_t count) override;
    bool seek(std::int64_t offset, SeekOrigin origin) override;
    std::int64_t tell() const override;
    bool end_of_file() const override;
    bool has_error() const override;
    bool is_opened_for_reading() const override;
    bool close() override;
    bool exists() const override;
    void flush() override;
    IntrusivePointer<File> clone() const override;
    bool remove() override;
    bool open_for_writing() override;
    bool open_for_reading_and_writing(bool truncate) override;
    bool is_opened_for_writing() const override;
    bool is_opened_for_reading_and_writing() const override;
    std::size_t write(void const* buffer, std::size_t size, std::size_t count) override;

    std::FILE* handle = nullptr;
    FilePath file_path;
    FilePath system_file_path;
    std::string native_path;
    bool opened_for_reading = false;
    bool opened_for_writing = false;
    bool read_since_seek = false;
    bool written_since_flush = false;
    bool buffered = false;
    bool delete_on_close = false;

    void report_write_failure() const;
    void close_open_handle();
    void adopt_opened_handle(std::FILE* opened);

private:
    void reset_open_state();
};
}
