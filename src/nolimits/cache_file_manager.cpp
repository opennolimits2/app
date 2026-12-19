#include "nolimits/cache_file_manager.hpp"

#include "engine/allege.hpp"
#include "engine/compression.hpp"
#include "engine/crc32.hpp"
#include "engine/file.hpp"
#include "engine/intern/memory_file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_system.hpp"
#include "engine/log_function.hpp"
#include "nolimits/settings.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int64_t MAXIMUM_CACHE_SIZE = 0x3200000;
constexpr std::uint32_t CACHE_FILE_VERSION = 0x10005;
constexpr std::uint32_t CACHE_FILE_INITIAL_HIT_COUNT = 0x100;
constexpr std::uint32_t CACHE_FILE_MAGIC = 0xe74dc388;
constexpr std::uint32_t CACHE_FILE_OBFUSCATION_KEY = 0xaffeaffe;
constexpr std::uint32_t CRC_POLYNOMIAL = 0xedb88320;
constexpr std::uint8_t COMPRESSION_OBFUSCATION_KEY = 0xaa;

struct CacheEntryHitCountLess {
    bool operator()(CacheEntry const& left, CacheEntry const& right) const {
        return left.hit_count < right.hit_count;
    }
};

}

std::vector<engine::FilePath> CacheFileManager::cache_file_paths(engine::FilePath const& directory) {
    std::vector<engine::FilePath> paths;
    auto const found = engine::find_files(directory, "*.nl2cache", true);
    for (auto const* entry = found.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type == engine::FileFindType::file) {
            paths.emplace_back().text = entry->path;
        }
    }
    return paths;
}

void CacheFileManager::cache_file_path(engine::FilePath const& path, engine::FilePath& result) const {
    constexpr char HEXADECIMAL_DIGITS[] = "0123456789ABCDEF";
    std::string name;
    name = path.text;
    std::string encoded;
    for (std::size_t index = 0; index < name.size(); ++index) {
        auto const character = static_cast<std::uint8_t>(name[index]);
        if ('a' <= character && character <= 'z') {
            encoded.push_back(static_cast<char>(-0x25 - character));
        } else if ('A' <= character && character <= 'Z') {
            encoded.push_back(static_cast<char>(-0x45 - character));
        } else if (static_cast<std::uint8_t>(character - 0x30) <= 9) {
            encoded.push_back(static_cast<char>(character + 0x17));
        } else if (character == 0x3a) {
            encoded.push_back(0x7e);
        } else if (character == 0x2f) {
            encoded.push_back(0x2d);
        } else if (character == 0x2e) {
            encoded.push_back(0x2b);
        } else {
            encoded.push_back(HEXADECIMAL_DIGITS[character & 0xf]);
            encoded.push_back(HEXADECIMAL_DIGITS[character >> 4]);
        }
    }
    result.assign(directory);
    engine::FilePath encoded_path;
    encoded_path.text = encoded;
    result.append_path(encoded_path);
    result.append(extension.c_str());
}

engine::IntrusivePointer<engine::File> CacheFileManager::load_cached_file(engine::File* source, engine::FilePath const& path) {
    engine::IntrusivePointer<engine::File> result;
    ASSERT(source != nullptr);
    std::uint32_t magic = 0;
    std::uint32_t checksum = 0;
    std::uint32_t compressed_size = 0;
    std::uint32_t uncompressed_size = 0;
    if (!source->read_uint32_big_endian(magic)) {
        return result;
    }
    if (!source->read_uint32_big_endian(checksum)) {
        return result;
    }
    if (!source->read_uint32_big_endian(compressed_size)) {
        return result;
    }
    if (!source->read_uint32_big_endian(uncompressed_size)) {
        return result;
    }
    if (obfuscated) {
        magic ^= CACHE_FILE_OBFUSCATION_KEY;
        checksum ^= CACHE_FILE_OBFUSCATION_KEY;
        compressed_size ^= CACHE_FILE_OBFUSCATION_KEY;
        uncompressed_size ^= CACHE_FILE_OBFUSCATION_KEY;
    }
    if (magic != CACHE_FILE_MAGIC) {
        return result;
    }
    result = engine::intern::create_memory_file(path, uncompressed_size, nullptr, false);
    auto* const file = result.get();
    file->open_for_writing();
    engine::FileCompression compression;
    if (obfuscated) {
        compression.xor_key = COMPRESSION_OBFUSCATION_KEY;
    }
    auto const decompressed = compression.decompress(source, compressed_size, file, engine::CompressionFormat::zlib);
    if (!decompressed) {
        file->close();
        result.reset();
        return result;
    }
    file->close();
    engine::Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    file->open_for_reading();
    if (uncompressed_size != 0) {
        for (std::uint64_t index = 0; index < uncompressed_size; ++index) {
            auto const byte = static_cast<std::uint8_t>(file->read_byte());
            crc.update(&byte, 1);
        }
    }
    file->close();
    if (checksum != ~crc.state) {
        result.reset();
    }
    return result;
}

void CacheFileManager::store_cached_file(engine::File* source, engine::File* destination) {
    auto const size = source->size();
    ASSERT(size < std::int64_t(UINT32_MAX));
    engine::Crc32 crc;
    crc.initialize(CRC_POLYNOMIAL);
    auto const position = source->tell();
    for (std::int64_t remaining = size; remaining >= 1; --remaining) {
        auto const byte = static_cast<std::uint8_t>(source->read_byte());
        crc.update(&byte, 1);
    }
    source->seek(position, engine::SeekOrigin::begin);
    auto const checksum = crc.state;
    std::uint32_t const key = obfuscated ? CACHE_FILE_OBFUSCATION_KEY : 0;
    destination->write_uint32_big_endian(key ^ CACHE_FILE_MAGIC);
    destination->write_uint32_big_endian(~(checksum ^ key));
    auto const size_position = destination->tell();
    destination->write_uint32_big_endian(0);
    destination->write_uint32_big_endian(key ^ static_cast<std::uint32_t>(size));
    engine::FileCompression compression;
    if (obfuscated) {
        compression.xor_key = COMPRESSION_OBFUSCATION_KEY;
    }
    std::int64_t uncompressed_size = 0;
    std::int64_t compressed_size = 0;
    compression.compress(source, destination, engine::CompressionFormat::zlib, &compressed_size, &uncompressed_size, nullptr);
    ASSERT(compressed_size < std::int64_t(UINT32_MAX));
    auto const end_position = destination->tell();
    destination->seek(size_position, engine::SeekOrigin::begin);
    destination->write_uint32_big_endian(key ^ static_cast<std::uint32_t>(compressed_size));
    destination->seek(end_position, engine::SeekOrigin::begin);
}

std::int32_t CacheFileManager::update_cache_entry_hit_count(engine::FilePath const& path, bool increase, bool halve) {
    std::uint32_t count = 0;
    auto const reference = engine::open_normal_file(path);
    auto* const file = reference.get();
    if (file == nullptr) {
        return 0;
    }
    auto const modifies = increase || halve;
    auto const opened = modifies ? file->open_for_reading_and_writing(false) : file->open_for_reading();
    if (!opened) {
        return 0;
    }
    file->seek(4, engine::SeekOrigin::begin);
    file->read_uint32_big_endian(count);
    if (modifies) {
        if (increase) {
            count = count > 0xffffffffu - 0x82 ? 0xffffffffu : count + 0x80;
        }
        if (halve) {
            count >>= 1;
        }
        file->seek(4, engine::SeekOrigin::begin);
        file->write_uint32_big_endian(count);
    }
    file->close();
    return static_cast<std::int32_t>(count);
}

engine::IntrusivePointer<engine::File> CacheFileManager::read_cached_file(engine::FilePath const* path, bool remove_rejected, std::uint32_t size, void const* header) {
    engine::FilePath cache_path;
    engine::IntrusivePointer<engine::File> result;
    cache_file_path(*path, cache_path);
    auto const source = engine::open_normal_file(cache_path);
    if (source == nullptr || !source->open_for_reading()) {
        return result;
    }
    auto const rejected = [&] {
        source->close();
        if (remove_rejected) {
            source->remove();
        }
        return std::move(result);
    };
    std::uint32_t version = 0;
    std::uint32_t hit_count = 0;
    std::uint32_t reserved = 0;
    std::uint32_t stored_size = 0;
    if (!source->read_uint32_big_endian(version) || version != CACHE_FILE_VERSION) {
        return rejected();
    }
    if (!source->read_uint32_big_endian(hit_count) || !source->read_uint32_big_endian(reserved)) {
        return rejected();
    }
    if (!source->read_uint32_big_endian(stored_size) || stored_size != size) {
        return rejected();
    }
    auto const* expected = static_cast<std::uint8_t const*>(header);
    for (std::uint32_t remaining = size; remaining != 0; --remaining) {
        auto const stored = source->read_byte();
        if (stored == -1 || *expected != static_cast<std::uint8_t>(stored)) {
            return rejected();
        }
        ++expected;
    }
    result = load_cached_file(source.get(), *path);
    source->close();
    if (result != nullptr) {
        update_cache_entry_hit_count(cache_path, true, false);
    } else if (remove_rejected) {
        source->remove();
    }
    return result;
}

void CacheFileManager::write_cached_file(engine::File* file, engine::FilePath const* path, std::uint32_t size, void const* header) {
    if (!file->open_for_reading()) {
        return;
    }
    engine::FilePath cache_path;
    cache_file_path(*path, cache_path);
    auto const destination = engine::open_normal_file(cache_path);
    if (destination != nullptr && destination->open_for_writing()) {
        destination->write_uint32_big_endian(CACHE_FILE_VERSION);
        destination->write_uint32_big_endian(CACHE_FILE_INITIAL_HIT_COUNT);
        destination->write_uint32_big_endian(0u);
        destination->write_uint32_big_endian(size);
        auto const* bytes = static_cast<std::uint8_t const*>(header);
        for (std::uint32_t index = 0; index != size; ++index) {
            destination->write_byte(bytes[index]);
        }
        store_cached_file(file, destination.get());
        destination->close();
        this->size += destination->size();
        if (this->size > maximum_size) {
            trim(maximum_size);
        }
    }
    file->close();
}

CacheFileManager::CacheFileManager(engine::FilePath const& directory, char const* extension, bool obfuscated, std::int64_t maximum_size)
    : directory(directory), extension(extension == nullptr ? "" : extension), maximum_size(maximum_size), obfuscated(obfuscated) {
    size = compute_size();
    if (size > maximum_size) {
        trim(maximum_size);
    }
}

std::int64_t CacheFileManager::compute_size() {
    auto const paths = cache_file_paths(directory);
    std::int64_t total = 0;
    for (auto const& path : paths) {
        auto const file = engine::open_normal_file(path);
        if (file == nullptr) {
            continue;
        }
        update_cache_entry_hit_count(path, false, true);
        total += file->size();
    }
    return total;
}

void CacheFileManager::trim(std::int64_t maximum) {
    size = 0;
    auto const paths = cache_file_paths(directory);
    std::vector<CacheEntry> entries;
    for (auto const& path : paths) {
        auto const file = engine::open_normal_file(path);
        if (file == nullptr) {
            continue;
        }
        auto const hit_count = static_cast<std::uint32_t>(update_cache_entry_hit_count(path, false, false));
        auto const file_size = file->size();
        size += file_size;
        entries.push_back({.size = file_size, .path = engine::FilePath(path), .hit_count = hit_count});
    }
    if (size > maximum) {
        std::sort(entries.begin(), entries.end(), CacheEntryHitCountLess{});
        while (size > maximum && !entries.empty()) {
            engine::System::remove_file(entries.front().path);
            size -= entries.front().size;
            entries.erase(entries.begin());
        }
        for (auto const& entry : entries) {
            update_cache_entry_hit_count(entry.path, false, true);
        }
    }
}

void create_cache_file_manager() {
    cache_file_manager.reset();
    engine::FilePath cache;
    if (cache_base_directory().text != application_data_path().text) {
        cache.assign(application_data_path());
        cache.append_component("cache");
        if (engine::File::path_exists(cache)) {
            engine::System::remove_directory(cache, true, true);
        }
    }
    cache.assign(cache_base_directory());
    cache.append_component("cache");
    if (engine::File::path_exists(cache) && !engine::File::path_is_directory(cache)) {
        engine::System::remove_file(cache);
    }
    if (!engine::File::path_exists(cache)) {
        engine::System::create_directory(cache);
    }
    if (!engine::File::path_exists(cache) || !engine::File::path_is_directory(cache)) {
        engine::leveled_log()(engine::LogLevel::warning, "%s\n", "Cache-File-Manager cannot be used");
        return;
    }
    cache_file_manager = std::make_unique<CacheFileManager>(cache, ".nl2cache", true, MAXIMUM_CACHE_SIZE);
}

}
