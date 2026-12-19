#include "engine/zipfile/zip_file.hpp"

#include "engine/allege.hpp"
#include "engine/compression.hpp"
#include "engine/crc32.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/log_function.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"
#include "engine/unicode.hpp"
#include "engine/utf8_decoder.hpp"
#include "engine/zipfile/case_insensitive_order.hpp"
#include "engine/zipfile/case_sensitive_order.hpp"
#include "engine/zipfile/file_from_zip.hpp"

#include <algorithm>
#include <array>
#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace engine::zipfile {

namespace {

template <typename... Arguments>
void log_formatted(char const* format, Arguments... arguments) {
    log_detail(format, arguments...);
}

}

void log_message(char const* format) {
    log_formatted(format);
}

void log_message(char const* format, char const* text) {
    log_formatted(format, text);
}

void log_message(char const* format, std::int32_t value) {
    log_formatted(format, value);
}

void log_message(char const* format, std::uint32_t value, std::int64_t offset) {
    log_formatted(format, value, offset);
}

namespace {

constexpr std::uint32_t LOCAL_FILE_HEADER_SIGNATURE = 0x04034b50;
constexpr std::uint32_t CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE = 0x02014b50;
constexpr std::uint32_t END_OF_CENTRAL_DIRECTORY_SIGNATURE = 0x06054b50;
constexpr std::uint32_t ZIP64_END_OF_CENTRAL_DIRECTORY_SIGNATURE = 0x06064b50;
constexpr std::uint32_t ZIP64_END_OF_CENTRAL_DIRECTORY_LOCATOR_SIGNATURE = 0x07064b50;
constexpr std::uint32_t DATA_DESCRIPTOR_SIGNATURE = 0x08074b50;
constexpr std::size_t SIGNATURE_SIZE = 4;
constexpr std::size_t LOCAL_FILE_HEADER_SIZE = 0x1a;
constexpr std::size_t CENTRAL_DIRECTORY_FILE_HEADER_SIZE = 0x2a;
constexpr std::size_t ZIP64_END_OF_CENTRAL_DIRECTORY_SIZE = 0x34;
constexpr std::size_t ZIP64_END_OF_CENTRAL_DIRECTORY_LOCATOR_SIZE = 0x10;
constexpr std::uint64_t ZIP64_END_OF_CENTRAL_DIRECTORY_FIXED_SIZE = 0x2c;
constexpr std::size_t DATA_DESCRIPTOR_SIZE = 0xc;
constexpr std::int64_t DATA_DESCRIPTOR_OVERHEAD = 0x10;
constexpr std::uint16_t EXTRA_FIELD_HEADER_SIZE = 4;
constexpr std::uint16_t ZIP64_EXTRA_FIELD = 1;
constexpr std::uint16_t ZIP64_EXTRA_VALUE_SIZE = 8;
constexpr std::uint64_t LARGEST_SEEKABLE_SIZE = 0x7ffffffffffffffe;
constexpr std::uint16_t encryption_flag = 0x1;
constexpr std::uint16_t data_descriptor_flag = 0x8;
constexpr std::uint16_t utf8_name_flag = 0x800;
constexpr std::uint16_t unsupported_flags = 0xf7f0;
constexpr std::uint16_t stored_method = 0;
constexpr std::uint16_t DEFLATED_METHOD = 8;
constexpr std::size_t SKIP_CHUNK_SIZE = 0x800;
constexpr std::uint16_t VERSION_NEEDED = 0x14;
constexpr std::uint16_t ZIP64_VERSION_NEEDED = 0x2d;
constexpr std::uint64_t LARGEST_ENTRY_COUNT = 0xfffe;
constexpr std::uint64_t LARGEST_PLAIN_VALUE = 0xfffffffe;
constexpr std::size_t LARGEST_NAME_SIZE = 0x10000;
constexpr std::uint16_t ZIP64_CENTRAL_EXTRA_SIZE = 0x1c;
constexpr std::uint16_t ZIP64_CENTRAL_EXTRA_DATA_SIZE = 0x18;
constexpr std::uint16_t ZIP64_LOCAL_EXTRA_SIZE = 0x14;
constexpr std::uint16_t ZIP64_LOCAL_EXTRA_DATA_SIZE = 0x10;
constexpr std::uint16_t ZIP64_END_VERSION = 0x2d;
constexpr std::uint32_t ZIP64_LOCATOR_DISK_COUNT = 1;
constexpr std::int64_t MEMORY_COMPRESSION_LIMIT = 0x100000;
constexpr std::uint32_t CRC32_POLYNOMIAL = 0xedb88320;
constexpr std::int64_t COPY_CHUNK_SIZE = 0x1000;

template <typename Value, std::size_t size>
Value load(std::array<std::uint8_t, size> const& bytes, std::size_t offset) {
    Value value;
    std::memcpy(&value, bytes.data() + offset, sizeof(value));
    return value;
}

void replace_backslashes(char* text) {
    for (; *text != 0; ++text) {
        if (*text == '\\') {
            *text = '/';
        }
    }
}

void log_with_path(char const* format, File* file) {
    std::string const text = file->path().text;
    log_message(format, text.c_str());
}

bool read_zip64_value(File* archive, std::uint64_t& value, std::uint16_t& data_size, std::uint16_t& after_header) {
    if (value != UINT32_MAX) {
        return true;
    }
    if (data_size < ZIP64_EXTRA_VALUE_SIZE) {
        return false;
    }
    archive->read_uint64(value);
    data_size = static_cast<std::uint16_t>(data_size - ZIP64_EXTRA_VALUE_SIZE);
    after_header = static_cast<std::uint16_t>(after_header - ZIP64_EXTRA_VALUE_SIZE);
    return true;
}

enum class ScanStep {
    next_record,
    finished,
};

ScanStep skip_extra_fields(File* archive, std::uint16_t extra_remaining, std::uint64_t& compressed_size, std::uint64_t& uncompressed_size) {
    auto failed = false;
    while (extra_remaining >= EXTRA_FIELD_HEADER_SIZE) {
        std::uint16_t header_id = 0;
        archive->read_uint16(header_id);
        std::uint16_t data_size = 0;
        archive->read_uint16(data_size);
        auto after_header = static_cast<std::uint16_t>(extra_remaining - EXTRA_FIELD_HEADER_SIZE);
        if (data_size > after_header) {
            log_message("ZipFile: cannot decode extra field\n");
            failed = true;
            extra_remaining = after_header;
            break;
        }
        if (header_id != ZIP64_EXTRA_FIELD) {
            archive->seek(data_size, SeekOrigin::current);
            extra_remaining = static_cast<std::uint16_t>(after_header - data_size);
            continue;
        }
        if (!read_zip64_value(archive, uncompressed_size, data_size, after_header) ||
            !read_zip64_value(archive, compressed_size, data_size, after_header)) {
            log_message("ZipFile: cannot decode extra field\n");
            failed = true;
            extra_remaining = after_header;
            break;
        }
        if (data_size != 0) {
            archive->seek(data_size, SeekOrigin::current);
            after_header = static_cast<std::uint16_t>(after_header - data_size);
        }
        extra_remaining = after_header;
        break;
    }
    if (extra_remaining != 0 && !archive->seek(extra_remaining, SeekOrigin::current)) {
        log_message("ZipFile: cannot seek in zip file\n");
        return ScanStep::finished;
    }
    return failed ? ScanStep::finished : ScanStep::next_record;
}

ScanStep find_data_descriptor(File* archive) {
    auto const distance_bias = -DATA_DESCRIPTOR_OVERHEAD - archive->tell();
    std::array<std::uint8_t, SIGNATURE_SIZE> window;
    if (archive->read(window.data(), SIGNATURE_SIZE, 1) != 1) {
        log_message("ZipFile: cannot find data descriptor signature\n");
        return ScanStep::finished;
    }
    for (;;) {
        if (load<std::uint32_t>(window, 0) == DATA_DESCRIPTOR_SIGNATURE) {
            std::array<std::uint8_t, DATA_DESCRIPTOR_SIZE> descriptor;
            if (archive->read(descriptor.data(), DATA_DESCRIPTOR_SIZE, 1) != 1) {
                log_message("ZipFile: cannot find data descriptor signature\n");
                return ScanStep::finished;
            }
            auto const described_size = load<std::uint32_t>(descriptor, 4);
            if (distance_bias + archive->tell() == static_cast<std::int64_t>(described_size)) {
                std::uint32_t following = 0;
                if (archive->read(&following, SIGNATURE_SIZE, 1) != 1) {
                    log_message("ZipFile: cannot find data descriptor signature\n");
                    return ScanStep::finished;
                }
                archive->seek(-static_cast<std::int64_t>(SIGNATURE_SIZE), SeekOrigin::current);
                if (following == CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE || following == LOCAL_FILE_HEADER_SIGNATURE) {
                    return ScanStep::next_record;
                }
            }
            archive->seek(-static_cast<std::int64_t>(DATA_DESCRIPTOR_SIZE), SeekOrigin::current);
        }
        window[0] = window[1];
        window[1] = window[2];
        window[2] = window[3];
        if (archive->read(&window[3], 1, 1) != 1) {
            log_message("ZipFile: cannot find data descriptor signature\n");
            return ScanStep::finished;
        }
    }
}

ScanStep skip_local_file(File* archive, std::array<std::uint8_t, ZIP64_END_OF_CENTRAL_DIRECTORY_SIZE>& record) {
    if (archive->read(record.data(), LOCAL_FILE_HEADER_SIZE, 1) != 1) {
        log_message("ZipFile: cannot read from zip file\n");
        return ScanStep::finished;
    }
    auto const flags = load<std::uint16_t>(record, 2);
    std::uint64_t compressed_size = load<std::uint32_t>(record, 14);
    std::uint64_t uncompressed_size = load<std::uint32_t>(record, 18);
    auto const name_length = load<std::uint16_t>(record, 22);
    auto const extra_length = load<std::uint16_t>(record, 24);
    if (!archive->seek(name_length, SeekOrigin::current)) {
        log_message("ZipFile: cannot seek in zip file\n");
        return ScanStep::finished;
    }
    if (extra_length != 0 && skip_extra_fields(archive, extra_length, compressed_size, uncompressed_size) == ScanStep::finished) {
        return ScanStep::finished;
    }
    if ((flags & data_descriptor_flag) == 0) {
        if (compressed_size > LARGEST_SEEKABLE_SIZE) {
            log_message("ZipFile: stored file too large\n");
            return ScanStep::finished;
        }
        if (!archive->seek(static_cast<std::int64_t>(compressed_size), SeekOrigin::current)) {
            log_message("ZipFile: cannot seek in zip file\n");
            return ScanStep::finished;
        }
        return ScanStep::next_record;
    }
    if (compressed_size == 0) {
        return find_data_descriptor(archive);
    }
    if (compressed_size > LARGEST_SEEKABLE_SIZE) {
        log_message("ZipFile: stored file too large\n");
        return ScanStep::finished;
    }
    auto const skipped = archive->seek(static_cast<std::int64_t>(compressed_size), SeekOrigin::current);
    if (!skipped) {
        log_message("ZipFile: cannot seek in zip file\n");
    }
    if (!archive->seek(static_cast<std::int64_t>(DATA_DESCRIPTOR_SIZE), SeekOrigin::current)) {
        log_message("ZipFile: cannot seek in zip file\n");
        return ScanStep::finished;
    }
    return skipped ? ScanStep::next_record : ScanStep::finished;
}

}

IntrusivePointer<File> ZipFile::create_file_from_zip(File* base, bool case_sensitive, FilePath const& path, FileInfo const& info) {
    return IntrusivePointer<File>(new FileFromZip(base, case_sensitive, path, info));
}

bool ZipFile::read_central_directory_file_header(File* archive, FileInfo& info) {
    std::array<std::uint8_t, CENTRAL_DIRECTORY_FILE_HEADER_SIZE> header;
    if (archive->read(header.data(), CENTRAL_DIRECTORY_FILE_HEADER_SIZE, 1) != 1) {
        return false;
    }
    info.compressed_size = load<std::uint32_t>(header, 16);
    info.uncompressed_size = load<std::uint32_t>(header, 20);
    info.dos_time = load<std::uint16_t>(header, 8);
    info.dos_date = load<std::uint16_t>(header, 10);
    info.bit_flags = load<std::uint16_t>(header, 4);
    info.compression_method = load<std::uint16_t>(header, 6);
    info.crc32 = load<std::uint32_t>(header, 12);
    std::size_t const name_length = load<std::uint16_t>(header, 24);
    auto extra_remaining = load<std::uint16_t>(header, 26);
    auto const comment_length = load<std::uint16_t>(header, 28);
    info.internal_attributes = load<std::uint16_t>(header, 32);
    info.external_attributes = load<std::uint32_t>(header, 34);
    info.relative_file_start_offset = load<std::uint32_t>(header, 38);
    std::string name(name_length, '\0');
    if (archive->read(name.data(), name_length, 1) != 1) {
        return false;
    }
    while (extra_remaining >= EXTRA_FIELD_HEADER_SIZE) {
        std::uint16_t header_id = 0;
        std::uint16_t data_size = 0;
        archive->read_uint16(header_id);
        archive->read_uint16(data_size);
        auto after_header = static_cast<std::uint16_t>(extra_remaining - EXTRA_FIELD_HEADER_SIZE);
        if (data_size > after_header) {
            System::set_last_error("ZipFile: cannot decode extra field");
            return false;
        }
        if (header_id == ZIP64_EXTRA_FIELD &&
            (!read_zip64_value(archive, info.uncompressed_size, data_size, after_header) ||
             !read_zip64_value(archive, info.compressed_size, data_size, after_header) ||
             !read_zip64_value(archive, info.relative_file_start_offset, data_size, after_header))) {
            System::set_last_error("ZipFile: cannot decode extra field");
            return false;
        }
        if (data_size != 0 && !archive->seek(data_size, SeekOrigin::current)) {
            return false;
        }
        extra_remaining = static_cast<std::uint16_t>(after_header - data_size);
    }
    if (extra_remaining != 0 && !archive->seek(extra_remaining, SeekOrigin::current)) {
        return false;
    }
    if (comment_length != 0 && !archive->seek(comment_length, SeekOrigin::current)) {
        return false;
    }
    replace_backslashes(name.data());
    info.is_directory = name_length != 0 && name[name_length - 1] == '/';
    info.name.set_text(name.c_str());
    return true;
}

ZipFile::~ZipFile() = default;

bool ZipFile::open(File* archive, bool cache) {
    close();
    valid = false;
    cache_directory = cache;
    if (file.get() != archive) {
        file = IntrusivePointer<File>::retained(archive);
    }
    path.assign(archive->path());
    file_was_opened = archive->is_opened_for_reading();
    if (!file_was_opened && !archive->open_for_reading()) {
        log_with_path("%s: Cannot open zip file\n", archive);
        return valid;
    }
    central_directory_offset = scan_directory(file.get());
    if (central_directory_offset == 0) {
        log_with_path("%s: cannot scan zipfile directory\n", archive);
        return valid;
    }
    mode = OpenMode::reading;
    valid = true;
    return valid;
}

bool ZipFile::close() {
    auto closed = true;
    if (file != nullptr) {
        if (mode == OpenMode::writing) {
            closed = write_central_directory();
        }
        if (!file_was_opened) {
            file->close();
        }
        file.reset();
    }
    path.clear();
    central_directory_offset = 0;
    mode = OpenMode::closed;
    file_was_opened = false;
    valid = true;
    cache_directory = false;
    file_info_map.clear();
    file_info_map_case_insensitive.clear();
    file_info_linear_vector.clear();
    return closed;
}

std::int64_t ZipFile::scan_directory(File* archive) {
    FileInfo info;
    file_info_map.clear();
    file_info_map_case_insensitive.clear();
    file_info_linear_vector.clear();
    if (!archive->seek(0, SeekOrigin::begin)) {
        log_message("ZipFile: cannot seek in zip file\n");
        return 0;
    }
    std::int64_t central_directory = 0;
    std::array<std::uint8_t, ZIP64_END_OF_CENTRAL_DIRECTORY_SIZE> record;
    for (;;) {
        if (archive->read(record.data(), SIGNATURE_SIZE, 1) != 1) {
            log_message("ZipFile: cannot read from zip file\n");
            return central_directory;
        }
        auto const signature = load<std::uint32_t>(record, 0);
        auto step = ScanStep::finished;
        switch (signature) {
        case LOCAL_FILE_HEADER_SIGNATURE:
            step = skip_local_file(archive, record);
            break;
        case CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE:
            if (central_directory == 0) {
                central_directory = archive->tell() - static_cast<std::int64_t>(SIGNATURE_SIZE);
            }
            if (!cache_directory) {
                return central_directory;
            }
            if (!read_central_directory_file_header(archive, info)) {
                log_message("ZipFile:: cannot read central dir file header\n");
                return central_directory;
            }
            add_file_info(info);
            step = ScanStep::next_record;
            break;
        case END_OF_CENTRAL_DIRECTORY_SIGNATURE:
            return central_directory;
        case ZIP64_END_OF_CENTRAL_DIRECTORY_SIGNATURE: {
            if (archive->read(record.data(), ZIP64_END_OF_CENTRAL_DIRECTORY_SIZE, 1) != 1) {
                log_message("ZipFile: cannot read from zip file\n");
                return central_directory;
            }
            auto const record_size = load<std::uint64_t>(record, 0);
            if (record_size > ZIP64_END_OF_CENTRAL_DIRECTORY_FIXED_SIZE &&
                !archive->seek(static_cast<std::int64_t>(record_size - ZIP64_END_OF_CENTRAL_DIRECTORY_FIXED_SIZE), SeekOrigin::current)) {
                log_message("ZipFile: cannot read from zip file\n");
                return central_directory;
            }
            step = ScanStep::next_record;
            break;
        }
        case ZIP64_END_OF_CENTRAL_DIRECTORY_LOCATOR_SIGNATURE:
            if (archive->read(record.data(), ZIP64_END_OF_CENTRAL_DIRECTORY_LOCATOR_SIZE, 1) != 1) {
                log_message("ZipFile: cannot read from zip file\n");
                return central_directory;
            }
            step = ScanStep::next_record;
            break;
        default:
            log_message("ZipFile: unexpected signature 0x%x at offset %" PRId64 "\n", signature,
                        archive->tell() - static_cast<std::int64_t>(SIGNATURE_SIZE));
            return central_directory;
        }
        if (step == ScanStep::finished) {
            return central_directory;
        }
    }
}

void ZipFile::add_file_info(FileInfo const& info) {
    ASSERT(file_info_linear_vector.size() < std::size_t(INT32_MAX));
    if (file_info_map.find(info.name) == file_info_map.end()) {
        file_info_map.emplace(info.name, info);
        file_info_linear_vector.push_back(info);
    }
    if (file_info_map_case_insensitive.find(info.name) == file_info_map_case_insensitive.end()) {
        file_info_map_case_insensitive.emplace(info.name, info);
    }
}

bool ZipFile::open_for_writing(File* archive) {
    close();
    if (file.get() != archive) {
        file = IntrusivePointer<File>::retained(archive);
    }
    path.assign(archive->path());
    if (archive->is_opened_for_writing()) {
        file_was_opened = true;
        valid = true;
    } else {
        file_was_opened = false;
        valid = archive->open_for_writing();
        if (!valid) {
            return false;
        }
    }
    mode = OpenMode::writing;
    return true;
}

bool ZipFile::write_central_directory() {
    if (file == nullptr || mode != OpenMode::writing) {
        System::set_last_error("zip not opened for writing");
    } else if (!valid) {
        System::set_last_error("invalid zip file state");
    }
    auto written = false;
    if (valid) {
        std::string name;
        auto const start = file->tell();
        auto const count = file_info_linear_vector.size();
        auto zip64 = count > LARGEST_ENTRY_COUNT || start > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE) ||
                     std::any_of(file_info_linear_vector.begin(), file_info_linear_vector.end(), [](FileInfo const& info) { return info.zip64; });
        for (auto const& info : file_info_linear_vector) {
            auto const entry_zip64 = info.zip64 || info.uncompressed_size > LARGEST_PLAIN_VALUE || info.compressed_size > LARGEST_PLAIN_VALUE ||
                                     info.relative_file_start_offset > LARGEST_PLAIN_VALUE;
            file->write_uint32(CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE);
            auto const version = entry_zip64 ? ZIP64_VERSION_NEEDED : VERSION_NEEDED;
            file->write_uint16(version);
            file->write_uint16(version);
            file->write_uint16(info.bit_flags);
            file->write_uint16(info.compression_method);
            file->write_uint16(info.dos_time);
            file->write_uint16(info.dos_date);
            file->write_uint32(info.crc32);
            if (entry_zip64) {
                file->write_uint32(UINT32_MAX);
                file->write_uint32(UINT32_MAX);
            } else {
                ASSERT(info.compressed_size < UINT32_MAX);
                ASSERT(info.uncompressed_size < UINT32_MAX);
                file->write_uint32(static_cast<std::uint32_t>(info.compressed_size));
                file->write_uint32(static_cast<std::uint32_t>(info.uncompressed_size));
            }
            name = info.name.text;
            if (name.size() >= LARGEST_NAME_SIZE) {
                throw_runtime_exception("path too long");
            }
            file->write_uint16(static_cast<std::uint16_t>(name.size()));
            file->write_uint16(info.zip64 ? ZIP64_CENTRAL_EXTRA_SIZE : 0);
            file->write_uint16(0);
            file->write_uint16(0);
            file->write_uint16(0);
            file->write_uint32(0);
            if (entry_zip64) {
                file->write_uint32(UINT32_MAX);
            } else {
                ASSERT(info.relative_file_start_offset < UINT32_MAX);
                file->write_uint32(static_cast<std::uint32_t>(info.relative_file_start_offset));
            }
            file->write(name.data(), name.size(), 1);
            if (entry_zip64) {
                file->write_uint16(ZIP64_EXTRA_FIELD);
                file->write_uint16(ZIP64_CENTRAL_EXTRA_DATA_SIZE);
                file->write_uint64(info.uncompressed_size);
                file->write_uint64(info.compressed_size);
                file->write_uint64(info.relative_file_start_offset);
            }
            zip64 = entry_zip64 || zip64;
        }
        auto const directory_size = file->tell() - start;
        if (directory_size > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE) || zip64) {
            auto const zip64_end = file->tell();
            file->write_uint32(ZIP64_END_OF_CENTRAL_DIRECTORY_SIGNATURE);
            file->write_uint64(ZIP64_END_OF_CENTRAL_DIRECTORY_FIXED_SIZE);
            file->write_uint16(ZIP64_END_VERSION);
            file->write_uint16(ZIP64_END_VERSION);
            file->write_uint32(0);
            file->write_uint32(0);
            file->write_uint64(count);
            file->write_uint64(count);
            file->write_uint64(static_cast<std::uint64_t>(directory_size));
            file->write_uint64(static_cast<std::uint64_t>(start));
            file->write_uint32(ZIP64_END_OF_CENTRAL_DIRECTORY_LOCATOR_SIGNATURE);
            file->write_uint32(0);
            file->write_uint64(static_cast<std::uint64_t>(zip64_end));
            file->write_uint32(ZIP64_LOCATOR_DISK_COUNT);
        }
        file->write_uint32(END_OF_CENTRAL_DIRECTORY_SIGNATURE);
        file->write_uint16(0);
        file->write_uint16(0);
        std::uint16_t const written_count = count < UINT16_MAX ? static_cast<std::uint16_t>(count) : UINT16_MAX;
        file->write_uint16(written_count);
        file->write_uint16(written_count);
        file->write_uint32(directory_size > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE) ? UINT32_MAX
                                                                                           : static_cast<std::uint32_t>(directory_size));
        file->write_uint32(start > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE) ? UINT32_MAX : static_cast<std::uint32_t>(start));
        file->write_uint16(0);
        written = !file->has_error();
        if (!written) {
            valid = false;
        }
    }
    if (!valid) {
        System::set_last_error("invalid zip file state");
    }
    return written;
}

bool ZipFile::add_file(File* source, FilePath const& name, bool compress) {
    auto const reject = [&](char const* message) {
        System::set_last_error(message);
        valid = false;
        return false;
    };
    if (source == nullptr) {
        return reject("invalid parameter");
    }
    if (mode != OpenMode::writing) {
        return reject("zip not opened for writing");
    }
    if (!valid) {
        return reject("zip file state not valid");
    }
    FileInfo info;
    DateTime modification_time;
    auto const header_offset = file->tell();
    auto const size = source->size();
    info.crc32 = 0;
    IntrusivePointer<File> temporary;
    std::int64_t compressed_size = 0;
    auto deflated = false;
    if (compress) {
        if (size >= MEMORY_COMPRESSION_LIMIT) {
            temporary = System::create_temporary_file();
            if (temporary == nullptr) {
                return false;
            }
        } else {
            temporary = intern::create_memory_file(
                FilePath(), static_cast<std::size_t>(static_cast<double>(size) * 1.2 + 4096.0), nullptr,
                false);
            temporary->open_for_reading_and_writing(true);
        }
        std::int64_t compressed = 0;
        std::int64_t uncompressed = 0;
        FileCompression compression;
        auto const compressed_ok =
            compression.compress(source, temporary.get(), CompressionFormat::raw_deflate, &compressed, &uncompressed, &info.crc32);
        if (!compressed_ok || uncompressed != size) {
            System::set_last_error("cannot compress file");
            return false;
        }
        auto const temporary_size = temporary->size();
        if (temporary_size != compressed) {
            System::set_last_error("cannot compress file");
            return false;
        }
        if (temporary_size < uncompressed) {
            temporary->seek(0, SeekOrigin::begin);
            compressed_size = compressed;
            deflated = true;
        } else {
            temporary->close();
            temporary = {};
            compressed_size = size;
        }
    }
    auto const zip64 = compressed_size > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE) || size > static_cast<std::int64_t>(LARGEST_PLAIN_VALUE);
    info.zip64 = zip64;
    info.bit_flags = utf8_name_flag;
    info.compression_method = deflated ? DEFLATED_METHOD : stored_method;
    info.uncompressed_size = 0;
    info.compressed_size = 0;
    info.relative_file_start_offset = static_cast<std::uint64_t>(header_offset);
    info.name.assign(name);
    std::string const text = name.text;
    if (source->get_modification_time(modification_time)) {
        info.dos_date = modification_time.dos_date();
        info.dos_time = modification_time.dos_time();
    } else {
        info.dos_date = 0;
        info.dos_time = 0;
    }
    file->write_uint32(LOCAL_FILE_HEADER_SIGNATURE);
    file->write_uint16(zip64 ? ZIP64_VERSION_NEEDED : VERSION_NEEDED);
    file->write_uint16(info.bit_flags);
    file->write_uint16(info.compression_method);
    file->write_uint16(info.dos_time);
    file->write_uint16(info.dos_date);
    auto const crc_position = file->tell();
    file->write_uint32(0);
    auto const size_placeholder = zip64 ? UINT32_MAX : 0;
    file->write_uint32(size_placeholder);
    file->write_uint32(size_placeholder);
    if (text.size() >= LARGEST_NAME_SIZE) {
        throw_runtime_exception("path too long");
    }
    file->write_uint16(static_cast<std::uint16_t>(text.size()));
    file->write_uint16(zip64 ? ZIP64_LOCAL_EXTRA_SIZE : 0);
    auto name_written = false;
    if (!file->has_error()) {
        name_written = file->write(text.data(), text.size(), 1) == 1;
    }
    std::int64_t descriptor_position = -1;
    if (zip64) {
        file->write_uint16(ZIP64_EXTRA_FIELD);
        file->write_uint16(ZIP64_LOCAL_EXTRA_DATA_SIZE);
        descriptor_position = file->tell();
        file->write_uint64(0);
        file->write_uint64(0);
    }
    auto copied = false;
    if (deflated) {
        info.compressed_size = static_cast<std::uint64_t>(compressed_size);
        info.uncompressed_size = static_cast<std::uint64_t>(size);
        temporary->seek(0, SeekOrigin::begin);
        if (name_written) {
            copied = file->copy_from(*temporary.get());
        }
        temporary->close();
        temporary = {};
    } else {
        Crc32 crc;
        crc.initialize(CRC32_POLYNOMIAL);
        auto const was_opened = source->is_opened_for_reading();
        std::int64_t saved_position = 0;
        std::int64_t copied_size = 0;
        auto readable = false;
        if (was_opened) {
            saved_position = source->tell();
            source->seek(0, SeekOrigin::begin);
            readable = name_written;
        } else {
            readable = name_written && source->open_for_reading();
        }
        if (readable) {
            copied_size = source->size();
            std::array<std::uint8_t, COPY_CHUNK_SIZE> buffer;
            for (auto remaining = copied_size; remaining > 0;) {
                auto const chunk = std::min(remaining, COPY_CHUNK_SIZE);
                auto const length = static_cast<std::size_t>(chunk);
                source->read(buffer.data(), length, 1);
                crc.update(buffer.data(), length);
                file->write(buffer.data(), length, 1);
                remaining -= chunk;
            }
            copied = true;
        }
        if (source->is_opened_for_reading()) {
            if (was_opened) {
                source->seek(saved_position, SeekOrigin::begin);
            } else {
                source->close();
            }
        }
        info.crc32 = ~crc.state;
        info.compressed_size = static_cast<std::uint64_t>(copied_size);
        info.uncompressed_size = static_cast<std::uint64_t>(copied_size);
    }
    add_file_info(info);
    auto const end_position = file->tell();
    file->seek(crc_position, SeekOrigin::begin);
    file->write_uint32(info.crc32);
    if (zip64) {
        ASSERT(descriptor_position != -1);
        file->seek(descriptor_position, SeekOrigin::begin);
        file->write_uint64(info.uncompressed_size);
        file->write_uint64(info.compressed_size);
    } else {
        file->write_uint32(static_cast<std::uint32_t>(info.compressed_size));
        file->write_uint32(static_cast<std::uint32_t>(info.uncompressed_size));
    }
    file->seek(end_position, SeekOrigin::begin);
    auto const failed = file->has_error();
    if (!copied || failed) {
        valid = false;
        return false;
    }
    return true;
}

bool ZipFile::find_file_info(File* base_file, FilePath const& name, bool case_sensitive, FileInfo& info) const {
    if (!valid) {
        return false;
    }
    if (cache_directory) {
        if (case_sensitive) {
            auto const found = file_info_map.find(name);
            if (found == file_info_map.end()) {
                return false;
            }
            info = found->second;
            return true;
        }
        auto const found = file_info_map_case_insensitive.find(name);
        if (found == file_info_map_case_insensitive.end()) {
            return false;
        }
        info = found->second;
        return true;
    }
    ASSERT(base_file != nullptr);
    if (!base_file->seek(central_directory_offset, SeekOrigin::begin)) {
        log_message("ZipFile: cannot seek in zip file\n");
    }
    for (;;) {
        std::uint32_t signature = 0;
        if (base_file->read(&signature, SIGNATURE_SIZE, 1) != 1) {
            log_message("ZipFile: cannot read in zip file\n");
            return false;
        }
        if (signature != CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE) {
            if (signature != END_OF_CENTRAL_DIRECTORY_SIGNATURE && signature != ZIP64_END_OF_CENTRAL_DIRECTORY_SIGNATURE) {
                log_message("ZipFile: unexpected signature found\n");
            }
            return false;
        }
        if (!read_central_directory_file_header(base_file, info)) {
            log_message("ZipFile: cannot read central dir file header\n");
            return false;
        }
        auto const difference = case_sensitive ? info.name.compare_case_sensitive(name) : info.name.compare_case_insensitive(name);
        if (difference == 0) {
            return true;
        }
    }
}

IntrusivePointer<File> ZipFile::open_file(FilePath const& name, bool case_sensitive) const {
    if (!valid) {
        return {};
    }
    FileInfo info;
    auto lookup_name = name;
    if (lookup_name.text.c_str()[0] != '/' && lookup_name.protocol_separator() != -1) {
        lookup_name.remove_protocol();
    }
    if (cache_directory) {
        if (!find_file_info(nullptr, lookup_name, case_sensitive, info)) {
            return {};
        }
        auto base = file->clone();
        return create_file_from_zip(base.get(), case_sensitive, name, info);
    }
    auto base = file->clone();
    if (!base->open_for_reading()) {
        return {};
    }
    auto const found = find_file_info(base.get(), lookup_name, case_sensitive, info);
    base->close();
    if (!found) {
        return {};
    }
    return create_file_from_zip(base.get(), case_sensitive, name, info);
}

IntrusivePointer<File> ZipFile::open_file_at(std::int64_t index) const {
    if (!valid) {
        return {};
    }
    auto const& entry = file_info_linear_vector.data()[index];
    auto base = file->clone();
    return create_file_from_zip(base.get(), true, entry.name, entry);
}

std::int64_t ZipFile::file_count() const {
    if (!valid) {
        return 0;
    }
    return static_cast<std::int32_t>(file_info_linear_vector.size());
}

FileInfo const* ZipFile::file_info(std::int64_t index) const {
    if (!valid) {
        return nullptr;
    }
    return file_info_linear_vector.data() + index;
}

FileFromZip::FileFromZip(File* base, bool case_sensitive_lookup, FilePath const& path, FileInfo const& entry)
    : File(false, false), base_file(IntrusivePointer<File>::retained(base)), file_path(path), info(entry), case_sensitive(case_sensitive_lookup) {
    auto const method = info.compression_method;
    if ((method | DEFLATED_METHOD) != DEFLATED_METHOD) {
        log_message("ZipFile: compression method not supported\n");
        return;
    }
    if ((info.bit_flags & encryption_flag) != 0) {
        log_message("ZipFile: encryption not supported\n");
        return;
    }
    auto const unsupported = info.bit_flags & unsupported_flags;
    if (unsupported != 0) {
        log_message("ZipFile: unsupported bit flags (%d)\n", static_cast<std::int32_t>(unsupported));
        return;
    }
    stored = method == stored_method;
    valid = true;
}

void convert_utf8_to_latin1(char const* text, std::string& latin1) {
    latin1.clear();
    Utf8Decoder decoder{.cursor = text};
    while (decoder.cursor != nullptr && *decoder.cursor != 0) {
        latin1.push_back(to_latin1(decoder.next()));
    }
}

void convert_latin1_to_utf8(char const* text, std::string& utf8) {
    utf8.clear();
    for (auto const* character = text; *character != 0; ++character) {
        auto const value = static_cast<std::uint8_t>(*character);
        std::array<char, 2> encoded{};
        std::size_t count = 1;
        if ((value & 0x80) != 0) {
            encoded[0] = static_cast<char>(0xc0 | (value >> 6));
            encoded[1] = static_cast<char>(0x80 | (value & 0x3f));
            count = 2;
        } else {
            encoded[0] = static_cast<char>(value);
        }
        utf8.insert(utf8.size(), encoded.data(), count);
    }
}

bool FileFromZip::seek_to_data() {
    FilePath local_name;
    if (!base_file->seek(static_cast<std::int64_t>(info.relative_file_start_offset), SeekOrigin::begin)) {
        log_message("ZipFile: cannot seek in zip file\n");
    }
    std::array<std::uint8_t, LOCAL_FILE_HEADER_SIZE> header;
    if (base_file->read(header.data(), SIGNATURE_SIZE, 1) != 1) {
        log_message("ZipFile: cannot read from zip file\n");
        return false;
    }
    auto const signature = load<std::uint32_t>(header, 0);
    if (signature == CENTRAL_DIRECTORY_FILE_HEADER_SIGNATURE) {
        return false;
    }
    if (signature != LOCAL_FILE_HEADER_SIGNATURE) {
        log_message("FileFromZip: unexpected signature 0x%x at offset %" PRId64 "\n", signature, base_file->tell());
        return false;
    }
    if (base_file->read(header.data(), LOCAL_FILE_HEADER_SIZE, 1) != 1) {
        log_message("ZipFile: cannot read from zip file\n");
        return false;
    }
    auto const flags = load<std::uint16_t>(header, 2);
    std::size_t const name_length = load<std::uint16_t>(header, 22);
    auto const extra_length = load<std::uint16_t>(header, 24);
    if (name_buffer.size() != name_length + 1) {
        if (name_buffer.capacity() != 0 && name_buffer.capacity() < name_length + 1) {
            auto const grown = static_cast<std::size_t>(static_cast<float>(name_buffer.capacity()) * 1.5f);
            std::vector<char> replacement;
            replacement.reserve(std::max(grown, name_length + 1));
            name_buffer.swap(replacement);
        }
        name_buffer.resize(name_length + 1);
    }
    if (base_file->read(name_buffer.data(), 1, name_length) != name_length) {
        log_message("ZipFile: cannot seek in zip file\n");
        return false;
    }
    auto* name = name_buffer.data();
    name[name_length] = 0;
    replace_backslashes(name);
    if ((flags & utf8_name_flag) != 0) {
        local_name.set_text(name);
    } else {
        std::string utf8;
        convert_latin1_to_utf8(name, utf8);
        local_name.set_text(utf8.c_str());
    }
    auto const difference = case_sensitive ? local_name.compare_case_sensitive(info.name) : local_name.compare_case_insensitive(info.name);
    if (difference != 0) {
        return false;
    }
    if (!base_file->seek(extra_length, SeekOrigin::current)) {
        log_message("ZipFile: cannot seek in zip file\n");
        return false;
    }
    return true;
}

bool FileFromZip::open_for_reading() {
    end_reached = false;
    if (opened || !valid) {
        return false;
    }
    if (!base_file->open_for_reading()) {
        log_message("FileFromZip: Cannot open file\n");
        valid = false;
        return false;
    }
    if (!seek_to_data()) {
        log_with_path("FileFromZip: Cannot seek to start position (%s)\n", this);
        valid = false;
        return false;
    }
    remaining_compressed_size = info.compressed_size;
    remaining_uncompressed_size = info.uncompressed_size;
    if (stored) {
        opened = true;
        return true;
    }
    if (input_buffer.empty()) {
        input_buffer.resize(INPUT_BUFFER_SIZE);
    }
    std::memset(&stream, 0, sizeof(stream));
    if (inflateInit2_(&stream, -MAX_WBITS, "1.2.12", static_cast<int>(sizeof(z_stream))) != Z_OK) {
        return false;
    }
    opened = true;
    return true;
}

bool FileFromZip::seek(std::int64_t offset, SeekOrigin origin) {
    if (!opened || !valid) {
        return false;
    }
    auto const length = static_cast<std::int64_t>(info.uncompressed_size);
    auto position = length - static_cast<std::int64_t>(remaining_uncompressed_size);
    std::int64_t target = 0;
    switch (origin) {
    case SeekOrigin::begin:
        target = offset;
        break;
    case SeekOrigin::current:
        target = position + offset;
        break;
    case SeekOrigin::end:
        target = length + offset;
        break;
    default:
        return false;
    }
    if (target == position) {
        return true;
    }
    if (target < 0 || target > length) {
        return false;
    }
    if (info.compression_method == stored_method) {
        auto const distance = target - position;
        if (!base_file->seek(distance, SeekOrigin::current)) {
            return false;
        }
        auto const remaining = remaining_uncompressed_size - static_cast<std::uint64_t>(distance);
        remaining_compressed_size = remaining;
        remaining_uncompressed_size = remaining;
        return true;
    }
    if (target < position) {
        if (!rewind()) {
            return false;
        }
        position = 0;
    }
    std::array<std::byte, SKIP_CHUNK_SIZE> skipped;
    for (auto distance = static_cast<std::uint64_t>(target - position); distance != 0;) {
        auto const chunk = std::min<std::uint64_t>(std::min(remaining_uncompressed_size, distance), SKIP_CHUNK_SIZE);
        if (chunk == 0) {
            valid = false;
            return false;
        }
        auto const items = read(skipped.data(), chunk, 1);
        distance -= chunk;
        if (items != 1) {
            return false;
        }
    }
    return true;
}

}
