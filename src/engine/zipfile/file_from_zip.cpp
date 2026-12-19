#include "engine/zipfile/file_from_zip.hpp"

#include "engine/system.hpp"
#include "engine/zipfile/zip_file.hpp"

#include <cinttypes>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace engine::zipfile {
FileFromZip::~FileFromZip() = default;

bool FileFromZip::rewind() {
    if (!opened) {
        return false;
    }
    if (!seek_to_data()) {
        return false;
    }
    remaining_compressed_size = info.compressed_size;
    remaining_uncompressed_size = info.uncompressed_size;
    if (stored) {
        return true;
    }
    inflateEnd(&stream);
    std::memset(&stream, 0, sizeof(stream));
    return inflateInit2_(&stream, -MAX_WBITS, "1.2.12", static_cast<int>(sizeof(z_stream))) == Z_OK;
}

FilePath const& FileFromZip::path() const {
    return file_path;
}

void FileFromZip::set_path(FilePath const& path) {
    file_path.assign(path);
}

std::int64_t FileFromZip::size() {
    return static_cast<std::int64_t>(info.uncompressed_size);
}

bool FileFromZip::get_modification_time(DateTime& time) const {
    time.set_from_dos(info.dos_date, info.dos_time);
    return true;
}

std::size_t FileFromZip::read(void* buffer, std::size_t size, std::size_t count) {
    if (!opened || count == 0 || size == 0 || !valid) {
        return 0;
    }
    auto total = count * size;
    if (total > remaining_uncompressed_size) {
        count = remaining_uncompressed_size / size;
        total = count * size;
        end_reached = true;
    }
    if (stored) {
        if (base_file->read(buffer, total, 1) != 1) {
            valid = false;
            return 0;
        }
        auto const remaining = remaining_compressed_size - total;
        remaining_compressed_size = remaining;
        remaining_uncompressed_size = remaining;
        return count;
    }
    stream.avail_out = static_cast<uInt>(total);
    stream.next_out = static_cast<Bytef*>(buffer);
    std::uint64_t produced = 0;
    while (valid && stream.avail_out != 0) {
        if (stream.avail_in == 0 && remaining_compressed_size != 0) {
            auto const chunk = std::min<std::uint64_t>(remaining_compressed_size, INPUT_BUFFER_SIZE);
            if (base_file->read(input_buffer.data(), chunk, 1) != 1) {
                valid = false;
            }
            remaining_compressed_size -= chunk;
            stream.avail_in = static_cast<uInt>(chunk);
            stream.next_in = input_buffer.data();
        }
        auto const status = inflate(&stream, Z_SYNC_FLUSH);
        if (status == Z_STREAM_END) {
            produced = total;
            break;
        }
        if (status != Z_OK) {
            valid = false;
            break;
        }
        produced = total - stream.avail_out;
    }
    remaining_uncompressed_size -= produced;
    return produced / size;
}

std::int64_t FileFromZip::tell() const {
    return static_cast<std::int64_t>(info.uncompressed_size - remaining_uncompressed_size);
}

bool FileFromZip::end_of_file() const {
    return end_reached;
}

bool FileFromZip::is_opened_for_reading() const {
    return opened;
}

bool FileFromZip::close() {
    if (!opened) {
        return false;
    }
    auto closed = true;
    if (stored) {
        opened = false;
    } else {
        input_buffer = {};
        opened = false;
        closed = inflateEnd(&stream) == Z_OK;
    }
    auto const base_closed = base_file->close();
    return closed && base_closed;
}

bool FileFromZip::exists() const {
    return base_file->exists();
}

IntrusivePointer<File> FileFromZip::clone() const {
    auto base = base_file->clone();
    return IntrusivePointer<File>(new FileFromZip(base.get(), case_sensitive, path(), info));
}
}
