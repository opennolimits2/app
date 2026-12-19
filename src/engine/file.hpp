#pragma once

#include "engine/date_time.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
struct File;
struct JobState;

enum class SeekOrigin : std::int32_t {
    begin = 0,
    current = 1,
    end = 2,
};

struct File : RefObject {
    File(bool writable_file, bool readable_and_writable_file);
    ~File() override;
    virtual FilePath const& path() const = 0;
    virtual void set_path(FilePath const& path) = 0;
    virtual std::int64_t size() = 0;
    virtual bool get_modification_time(DateTime& time) const = 0;
    virtual bool open_for_reading() = 0;
    virtual std::size_t read(void* buffer, std::size_t size, std::size_t count) = 0;
    virtual bool seek(std::int64_t offset, SeekOrigin origin) = 0;
    virtual std::int64_t tell() const = 0;
    virtual bool end_of_file() const = 0;
    virtual bool has_error() const;
    virtual bool is_opened_for_reading() const = 0;
    virtual bool close() = 0;
    virtual bool exists() const = 0;
    virtual void flush();
    virtual IntrusivePointer<File> clone() const = 0;
    virtual bool remove();
    virtual bool open_for_writing();
    virtual bool open_for_reading_and_writing(bool truncate);
    virtual bool is_opened_for_writing() const;
    virtual bool is_opened_for_reading_and_writing() const;
    virtual std::size_t write(void const* buffer, std::size_t size, std::size_t count);

    bool writable = false;
    bool readable_and_writable = false;

    static bool path_exists(FilePath const& path);
    static bool path_is_directory(FilePath const& path);
    static bool remove_file(FilePath const& path);

    bool is_opened() const {
        return is_opened_for_reading() || is_opened_for_writing() || is_opened_for_reading_and_writing();
    }

    std::int32_t read_byte();
    bool read_uint16(std::uint16_t& value);
    bool read_uint16_big_endian(std::uint16_t& value);
    bool read_uint32(std::uint32_t& value);
    bool read_uint32_big_endian(std::uint32_t& value);
    bool read_float(float& value);
    bool read_float_big_endian(float& value);
    bool read_double_big_endian(double& value);
    bool read_uint64(std::uint64_t& value);
    bool read_string(std::string& text);
    std::int32_t read_character();
    void unread_character();
    void read_line(std::string& line);

    bool write_byte(std::uint8_t value);
    bool write_text(char const* text, bool include_terminator);
    bool write_string(std::string const& text, bool include_terminator);
    bool write_float_big_endian(float value);
    bool write_double_big_endian(double value);
    bool write_uint32_big_endian(std::uint32_t value);
    bool write_uint32(std::uint32_t value);
    bool write_uint16(std::uint16_t value);
    bool write_uint16_big_endian(std::uint16_t value);
    bool write_uint64(std::uint64_t value);
    bool write_uint64_big_endian(std::uint64_t value);
    bool copy_from(File& source);
    std::string path_text() const;
};
}
