#include "engine/zipfile/archive_gzip.hpp"

#include "engine/compression.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/system.hpp"

#include <cstdint>
#include <string>
#include <utility>

namespace engine::zipfile {

namespace {

constexpr std::int64_t SMALLEST_GZ_FILE_SIZE = 0x12;
constexpr std::int32_t GZ_FIRST_MAGIC = 0x1f;
constexpr std::int32_t GZ_SECOND_MAGIC = 0x8b;
constexpr std::int32_t GZ_DEFLATE_METHOD = 8;
constexpr std::int32_t gz_reserved_flags = 0xe0;
constexpr std::int32_t gz_header_crc_flag = 0x2;
constexpr std::int32_t gz_extra_field_flag = 0x4;
constexpr std::int32_t gz_name_flag = 0x8;
constexpr std::int32_t gz_comment_flag = 0x10;
constexpr std::int64_t GZ_TRAILER_SIZE = 8;
constexpr std::int32_t LARGEST_COMPRESSED_SIZE_BITS = 31;

}

IntrusivePointer<File> create_file_from_gz(File* file) {
    IntrusivePointer<File> result;
    if (file == nullptr) {
        System::set_last_error("file is nullptr");
        return result;
    }
    auto const size = file->size();
    if (size < SMALLEST_GZ_FILE_SIZE) {
        System::set_last_error("file is not gz file");
        return result;
    }
    if (!file->open_for_reading()) {
        return result;
    }
    auto const first = file->read_byte();
    auto const second = file->read_byte();
    auto const method = file->read_byte();
    if (first != GZ_FIRST_MAGIC || second != GZ_SECOND_MAGIC || method != GZ_DEFLATE_METHOD) {
        System::set_last_error("file is not gz file");
        return result;
    }
    auto const flags = file->read_byte();
    if (flags == -1 || (flags & gz_reserved_flags) != 0) {
        System::set_last_error("file is not gz file");
        return result;
    }
    std::uint32_t modification_time = 0;
    std::uint16_t header_crc = 0;
    std::string text;
    file->read_uint32(modification_time);
    file->read_byte();
    file->read_byte();
    if ((flags & gz_extra_field_flag) != 0) {
        std::uint16_t extra_length = 0;
        file->read_uint16(extra_length);
        file->seek(extra_length, SeekOrigin::current);
    }
    if ((flags & gz_name_flag) != 0) {
        file->read_string(text);
    }
    if ((flags & gz_comment_flag) != 0) {
        file->read_string(text);
    }
    if ((flags & gz_header_crc_flag) != 0) {
        file->read_uint16(header_crc);
    }
    if (file->has_error()) {
        return result;
    }
    auto const compressed_size = size - file->tell() - GZ_TRAILER_SIZE;
    if (compressed_size < 0) {
        System::set_last_error("file is damaged");
        return result;
    }
    if ((static_cast<std::uint64_t>(compressed_size) >> LARGEST_COMPRESSED_SIZE_BITS) != 0) {
        System::set_last_error("file is too large");
        return result;
    }
    FileCompression compression;
    auto memory = intern::create_memory_file(file->path(), 0, nullptr, false);
    memory->open_for_writing();
    if (!compression.decompress(file, compressed_size, memory.get(), CompressionFormat::raw_deflate)) {
        return result;
    }
    memory->close();
    file->close();
    if (compression.failed) {
        System::set_last_error("file is damaged");
        return result;
    }
    result = std::move(memory);
    return result;
}

}
