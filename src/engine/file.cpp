#include "engine/file.hpp"

#include "engine/byte_order.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/system.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <utility>

namespace engine {

namespace {

constexpr std::size_t LINE_CHUNK_SIZE = 0x100;
constexpr std::size_t COPY_CHUNK_SIZE = 0x400;

}

File::File(bool writable_file, bool readable_and_writable_file) : writable(writable_file), readable_and_writable(readable_and_writable_file) {
}

File::~File() = default;

bool File::has_error() const {
    return false;
}

void File::flush() {}

bool File::remove() {
    return false;
}

bool File::open_for_writing() {
    return false;
}

bool File::open_for_reading_and_writing(bool) {
    return false;
}

bool File::is_opened_for_writing() const {
    return false;
}

bool File::is_opened_for_reading_and_writing() const {
    return false;
}

std::size_t File::write(void const*, std::size_t, std::size_t) {
    return 0;
}

std::string File::path_text() const {
    std::string text;
    path().get_text(text);
    return text;
}

std::int32_t File::read_byte() {
    std::uint8_t byte;
    auto const items = read(&byte, 1, 1);
    return items == 1 ? byte : -1;
}

bool File::read_uint16(std::uint16_t& value) {
    std::uint16_t stored;
    auto const items = read(&stored, sizeof(stored), 1);
    if (items == 1) {
        value = stored;
    }
    return items == 1;
}

bool File::read_uint16_big_endian(std::uint16_t& value) {
    std::array<std::uint8_t, 2> stored;
    auto const items = read(stored.data(), stored.size(), 1);
    if (items == 1) {
        value = Tools::load_big_endian<std::uint16_t>(stored.data());
    }
    return items == 1;
}

bool File::read_uint32(std::uint32_t& value) {
    std::uint32_t stored;
    auto const items = read(&stored, sizeof(stored), 1);
    if (items == 1) {
        value = stored;
    }
    return items == 1;
}

bool File::read_uint32_big_endian(std::uint32_t& value) {
    std::array<std::uint8_t, 4> stored;
    auto const items = read(stored.data(), stored.size(), 1);
    if (items == 1) {
        value = Tools::load_big_endian<std::uint32_t>(stored.data());
    }
    return items == 1;
}

bool File::read_float(float& value) {
    float stored;
    auto const items = read(&stored, sizeof(stored), 1);
    if (items == 1) {
        value = stored;
    }
    return items == 1;
}

bool File::read_float_big_endian(float& value) {
    std::array<std::uint8_t, 4> stored;
    auto const items = read(stored.data(), stored.size(), 1);
    if (items == 1) {
        value = std::bit_cast<float>(Tools::load_big_endian<std::uint32_t>(stored.data()));
    }
    return items == 1;
}

bool File::read_double_big_endian(double& value) {
    double stored;
    auto const items = read(&stored, sizeof(stored), 1);
    if (items == 1) {
        Tools::copy_reversed(&value, &stored, sizeof(stored));
    }
    return items == 1;
}

bool File::read_uint64(std::uint64_t& value) {
    return read(&value, sizeof(value), 1) == 1;
}

bool File::read_string(std::string& text) {
    text.clear();
    char character;
    auto read_one = read(&character, 1, 1) == 1;
    while (read_one && character != 0) {
        text.push_back(character);
        read_one = read(&character, 1, 1) == 1;
    }
    return read_one;
}

std::int32_t File::read_character() {
    std::uint8_t character;
    auto const items = read(&character, 1, 1);
    return items == 1 ? character : -1;
}

void File::unread_character() {
    if (tell() > 0) {
        seek(-1, SeekOrigin::current);
    }
}

void File::read_line(std::string& line) {
    line.clear();
    char character;
    if (read(&character, 1, 1) != 1) {
        return;
    }
    std::array<char, LINE_CHUNK_SIZE> pending;
    std::size_t pending_count = 0;
    while (character != '\r' && character != '\n') {
        if (pending_count == pending.size()) {
            line.append(pending.data(), pending.size());
            pending_count = 0;
        }
        pending[pending_count] = character;
        ++pending_count;
        if (read(&character, 1, 1) != 1) {
            if (pending_count > 0) {
                line.append(pending.data(), pending_count);
            }
            return;
        }
    }
    auto const partner = character == '\r' ? '\n' : '\r';
    if (read(&character, 1, 1) == 1 && character != partner && tell() > 0) {
        seek(-1, SeekOrigin::current);
    }
    if (pending_count > 0) {
        line.append(pending.data(), pending_count);
    }
}

bool File::write_byte(std::uint8_t value) {
    return write(&value, 1, 1) == 1;
}

bool File::write_text(char const* text, bool include_terminator) {
    auto const size = std::strlen(text) + include_terminator;
    return write(text, size, 1) == size;
}

bool File::write_string(std::string const& text, bool include_terminator) {
    auto const size = text.size() + include_terminator;
    return write(text.data(), size, 1) == size;
}

bool File::write_float_big_endian(float value) {
    std::array<std::uint8_t, 4> stored;
    Tools::store_big_endian(std::bit_cast<std::uint32_t>(value), stored.data());
    return write(stored.data(), stored.size(), 1) == 1;
}

bool File::write_double_big_endian(double value) {
    double stored;
    Tools::copy_reversed(&stored, &value, sizeof(value));
    return write(&stored, sizeof(stored), 1) == 1;
}

bool File::write_uint32_big_endian(std::uint32_t value) {
    std::array<std::uint8_t, 4> stored;
    Tools::store_big_endian(value, stored.data());
    return write(stored.data(), stored.size(), 1) == 1;
}

bool File::write_uint32(std::uint32_t value) {
    return write(&value, sizeof(value), 1) == 1;
}

bool File::write_uint16(std::uint16_t value) {
    return write(&value, sizeof(value), 1) == 1;
}

bool File::write_uint16_big_endian(std::uint16_t value) {
    std::array<std::uint8_t, 2> stored;
    Tools::store_big_endian(value, stored.data());
    return write(stored.data(), stored.size(), 1) == 1;
}

bool File::write_uint64(std::uint64_t value) {
    return write(&value, sizeof(value), 1) == 1;
}

bool File::write_uint64_big_endian(std::uint64_t value) {
    std::array<std::uint8_t, 8> stored;
    Tools::store_big_endian(value, stored.data());
    return write(stored.data(), stored.size(), 1) == 1;
}

bool File::copy_from(File& source) {
    if (&source == this) {
        return true;
    }
    auto destination_was_open = true;
    if (!is_opened_for_writing() && !is_opened_for_reading_and_writing()) {
        close();
        destination_was_open = false;
        if (!open_for_writing()) {
            close();
            return false;
        }
    }
    auto source_was_open = true;
    std::int64_t position = 0;
    if (source.is_opened_for_reading() || source.is_opened_for_reading_and_writing()) {
        position = source.tell();
        source.seek(0, SeekOrigin::begin);
    } else {
        source.close();
        source_was_open = false;
        if (!source.open_for_reading()) {
            source.close();
            if (!destination_was_open) {
                close();
            }
            return false;
        }
    }
    auto copied = true;
    std::array<std::byte, COPY_CHUNK_SIZE> buffer;
    for (auto remaining = static_cast<std::uint64_t>(source.size()); remaining != 0;) {
        auto const chunk = std::min<std::uint64_t>(remaining, buffer.size());
        if (source.read(buffer.data(), chunk, 1) != 1) {
            copied = false;
            break;
        }
        auto const written = write(buffer.data(), chunk, 1);
        remaining -= chunk;
        copied = written == 1;
        if (!copied) {
            break;
        }
    }
    if (source_was_open) {
        source.seek(position, SeekOrigin::begin);
    } else {
        source.close();
    }
    if (!destination_was_open) {
        close();
    }
    return copied;
}

bool File::path_exists(FilePath const& path) {
    if (path.text.empty()) {
        return false;
    }
    if (path.is_absolute()) {
        return System::path_exists(path);
    }
    if (path.protocol_separator() == -1) {
        return false;
    }
    auto const opened = open_file(path);
    if (opened == nullptr) {
        return false;
    }
    return opened->exists();
}

bool File::path_is_directory(FilePath const& path) {
    if (path.protocol_separator() != -1) {
        return false;
    }
    return System::path_is_directory(path);
}

bool File::remove_file(FilePath const& path) {
    return System::remove_file(path);
}
}
