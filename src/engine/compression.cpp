#include "engine/compression.hpp"

#include "engine/allege.hpp"
#include "engine/crc32.hpp"
#include "engine/system.hpp"

#include <cstddef>
#include <cstdint>
#include <zlib.h>

#include <algorithm>

namespace engine {

std::int64_t FileCompression::deflate_source(File* source, File* target, z_stream& stream, std::int64_t source_size, Crc32* checksum) {
    std::int64_t total = 0;
    auto flush = Z_NO_FLUSH;
    for (;;) {
        input_size = 0;
        std::size_t read_count = 0;
        if (!source->has_error() && !source->end_of_file()) {
            auto const remaining = source_size - source->tell();
            auto const space = static_cast<std::int64_t>(COMPRESSION_BUFFER_SIZE - input_size);
            auto const wanted = std::min(space, remaining);
            read_count = source->read(input_buffer.data() + input_size, 1, static_cast<std::size_t>(wanted));
            input_size += read_count;
            if (source->has_error()) {
                failed = true;
            }
        }
        if (read_count != 0) {
            stream.avail_in = static_cast<uInt>(input_size);
            stream.next_in = input_buffer.data();
            if (checksum != nullptr) {
                checksum->update(input_buffer.data(), input_size);
            }
        } else {
            stream.avail_in = 0;
            stream.next_in = nullptr;
            flush = Z_FINISH;
        }
        if (failed) {
            return total;
        }
        do {
            stream.avail_out = static_cast<uInt>(output_buffer_size);
            stream.next_out = output_buffer.data();
            if (deflate(&stream, flush) == Z_STREAM_ERROR) {
                System::set_last_error("Cannot compress data");
                failed = true;
                return total;
            }
            auto const produced = output_buffer_size - stream.avail_out;
            if (produced == 0) {
                continue;
            }
            if (xor_key != 0) {
                for (std::uint64_t index = 0; index < produced; ++index) {
                    output_buffer[index] ^= xor_key;
                }
            }
            if (target->write(output_buffer.data(), produced, 1) != 1) {
                failed = true;
                return total;
            }
            total += static_cast<std::int64_t>(produced);
        } while (stream.avail_out == 0);
        if (flush == Z_FINISH) {
            return total;
        }
    }
}

bool FileCompression::decompress(File* source, std::int64_t compressed_size, File* target, CompressionFormat format) {
    input_size = 0;
    output_buffer_size = 0;
    failed = false;
    auto const source_size = source->size();
    output_buffer_size = COMPRESSION_BUFFER_SIZE;
    z_stream stream;
    stream.avail_in = 0;
    stream.next_in = nullptr;
    stream.zalloc = nullptr;
    stream.zfree = nullptr;
    stream.opaque = nullptr;
    auto status = Z_OK;
    switch (format) {
    case CompressionFormat::raw_deflate:
        status = inflateInit2_(&stream, -MAX_WBITS, "1.2.12", static_cast<int>(sizeof(z_stream)));
        break;
    case CompressionFormat::gzip:
        status = inflateInit2_(&stream, MAX_WBITS + 16, "1.2.12", static_cast<int>(sizeof(z_stream)));
        break;
    default:
        status = inflateInit_(&stream, "1.2.12", static_cast<int>(sizeof(z_stream)));
        break;
    }
    if (status != Z_OK) {
        failed = true;
        System::set_last_error("inflateInit failed");
        return !failed;
    }
    auto streaming = true;
    while (streaming) {
        input_size = 0;
        stream.avail_in = 0;
        if (compressed_size == 0) {
            break;
        }
        std::size_t read_count = 0;
        if (!source->has_error() && !source->end_of_file()) {
            auto const available = source_size - source->tell();
            auto const wanted = std::min(available, compressed_size);
            auto const chunk = std::min(static_cast<std::int64_t>(COMPRESSION_BUFFER_SIZE - input_size), wanted);
            read_count = source->read(input_buffer.data() + input_size, 1, static_cast<std::size_t>(chunk));
            input_size += read_count;
            if (source->has_error()) {
                failed = true;
            }
        }
        stream.avail_in = static_cast<uInt>(read_count);
        auto const length = static_cast<std::uint32_t>(read_count);
        if (xor_key != 0) {
            for (std::uint32_t index = 0; index < length; ++index) {
                input_buffer[index] ^= xor_key;
            }
        }
        if (failed || length == 0) {
            break;
        }
        compressed_size -= length;
        stream.next_in = input_buffer.data();
        do {
            stream.avail_out = static_cast<uInt>(output_buffer_size);
            stream.next_out = output_buffer.data();
            status = inflate(&stream, Z_NO_FLUSH);
            if (status == Z_NEED_DICT || status == Z_DATA_ERROR || status == Z_MEM_ERROR) {
                failed = true;
                System::set_last_error(stream.msg);
                streaming = false;
                break;
            }
            auto const produced = output_buffer_size - stream.avail_out;
            if (target->write(output_buffer.data(), 1, produced) != produced || target->has_error()) {
                failed = true;
                streaming = false;
                break;
            }
        } while (stream.avail_out == 0);
        if (status == Z_STREAM_END) {
            break;
        }
    }
    inflateEnd(&stream);
    if (status != Z_STREAM_END) {
        failed = true;
    }
    return !failed;
}

bool FileCompression::compress(File* source, File* target, CompressionFormat format, std::int64_t* compressed_size,
                               std::int64_t* uncompressed_size, std::uint32_t* crc) {
    input_size = 0;
    failed = false;
    output_buffer_size = COMPRESSION_BUFFER_SIZE;
    auto const source_size = source->size();
    auto const was_opened = source->is_opened_for_reading();
    std::int64_t saved_position = 0;
    if (was_opened) {
        saved_position = source->tell();
        if (saved_position != 0) {
            source->seek(0, SeekOrigin::begin);
        }
    } else if (!source->open_for_reading()) {
        return false;
    }
    Crc32 checksum;
    if (crc != nullptr) {
        checksum.initialize(0xedb88320);
        *crc = 0;
    }
    *compressed_size = 0;
    *uncompressed_size = 0;
    z_stream stream;
    stream.zalloc = nullptr;
    stream.zfree = nullptr;
    stream.opaque = nullptr;
    auto initialized = Z_OK;
    switch (format) {
    case CompressionFormat::zlib:
        initialized = deflateInit_(&stream, Z_BEST_COMPRESSION, "1.2.12", static_cast<int>(sizeof(z_stream)));
        break;
    case CompressionFormat::gzip:
        initialized = deflateInit2_(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, MAX_WBITS + 16, 8, Z_DEFAULT_STRATEGY, "1.2.12",
                                    static_cast<int>(sizeof(z_stream)));
        break;
    case CompressionFormat::raw_deflate:
        initialized = deflateInit2_(&stream, Z_BEST_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY,
                                    "1.2.12", static_cast<int>(sizeof(z_stream)));
        break;
    default:
        ASSERT(false);
    }
    if (initialized != Z_OK) {
        failed = true;
        System::set_last_error("Cannot init zlib");
        return false;
    }
    auto const total = deflate_source(source, target, stream, source_size, crc != nullptr ? &checksum : nullptr);
    deflateEnd(&stream);
    *uncompressed_size = source_size;
    *compressed_size = total;
    if (crc != nullptr) {
        *crc = ~checksum.state;
    }
    if (source->is_opened_for_reading()) {
        if (was_opened) {
            source->seek(saved_position, SeekOrigin::begin);
        } else {
            source->close();
        }
    }
    return !failed;
}

}
