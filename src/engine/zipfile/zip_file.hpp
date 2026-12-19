#pragma once

#include "engine/date_time.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/zipfile/case_insensitive_order.hpp"
#include "engine/zipfile/case_sensitive_order.hpp"

#include <zlib.h>

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace engine::zipfile {
struct FileInfo {
    FilePath name;
    std::uint64_t relative_file_start_offset = 0;
    std::uint64_t compressed_size = 0;
    std::uint64_t uncompressed_size = 0;
    std::uint32_t crc32 = 0;
    std::uint16_t dos_time = 0;
    std::uint16_t dos_date = 0;
    std::uint16_t bit_flags = 0;
    std::uint16_t compression_method = 0;
    std::uint32_t external_attributes = 0;
    std::uint16_t internal_attributes = 0;
    bool is_directory = false;
    bool zip64 = false;
};

using FileInfoMap = std::map<FilePath, FileInfo, CaseSensitiveOrder>;
using FileInfoMapCaseInsensitive = std::map<FilePath, FileInfo, CaseInsensitiveOrder>;

enum class OpenMode {
    closed,
    reading,
    writing,
};

struct ZipFile {
    ZipFile() = default;
    virtual ~ZipFile();

    IntrusivePointer<File> file;
    FilePath path;
    std::int64_t central_directory_offset = 0;
    FileInfoMap file_info_map;
    FileInfoMapCaseInsensitive file_info_map_case_insensitive;
    std::vector<FileInfo> file_info_linear_vector;
    OpenMode mode = OpenMode::closed;
    bool file_was_opened = false;
    bool valid = true;
    bool cache_directory = false;

    bool open(File* archive, bool cache);
    bool open_for_writing(File* archive);
    bool close();
    bool write_central_directory();
    bool add_file(File* source, FilePath const& name, bool compress);
    std::int64_t scan_directory(File* archive);
    void add_file_info(FileInfo const& info);
    bool find_file_info(File* base_file, FilePath const& name, bool case_sensitive, FileInfo& info) const;
    IntrusivePointer<File> open_file(FilePath const& name, bool case_sensitive) const;
    IntrusivePointer<File> open_file_at(std::int64_t index) const;
    std::int64_t file_count() const;
    FileInfo const* file_info(std::int64_t index) const;

private:
    static IntrusivePointer<File> create_file_from_zip(File* base, bool case_sensitive, FilePath const& path, FileInfo const& info);
    static bool read_central_directory_file_header(File* archive, FileInfo& info);
};

inline constexpr std::size_t INPUT_BUFFER_SIZE = 0x4000;

void log_message(char const* format);
void log_message(char const* format, char const* text);
void log_message(char const* format, std::int32_t value);
void log_message(char const* format, std::uint32_t value, std::int64_t offset);
void convert_latin1_to_utf8(char const* text, std::string& utf8);
void convert_utf8_to_latin1(char const* text, std::string& latin1);
}
