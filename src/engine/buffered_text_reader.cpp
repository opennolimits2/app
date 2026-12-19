#include "engine/buffered_text_reader.hpp"

#include "engine/allege.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace engine {

namespace {

constexpr std::int64_t CHUNK_SIZE = 0x1000;
constexpr std::int64_t UNREAD_DISTANCE = 0x200;
constexpr std::size_t LINE_CHUNK_SIZE = 0x100;
constexpr std::int32_t END_OF_INPUT = -1;

}

BufferedTextReader::BufferedTextReader(File* source) : file(IntrusivePointer<File>::retained(source)) {
    ASSERT(!source->is_opened());
    if (source->is_opened()) {
        source->close();
    }
}

bool BufferedTextReader::open() {
    if (opened) {
        return false;
    }
    opened = file->open_for_reading();
    if (!opened) {
        return false;
    }
    buffer_position = 0;
    buffer_length = 0;
    auto const size = file->size();
    chunk_offset = 0;
    file_size = size;
    at_end = false;
    consumed = 0;
    return opened;
}

void BufferedTextReader::close() {
    if (!opened) {
        return;
    }
    file->close();
    buffer_position = 0;
    buffer_length = 0;
    chunk_offset = 0;
    file_size = 0;
    consumed = 0;
    opened = false;
    at_end = false;
}

std::int32_t BufferedTextReader::read_character() {
    if (at_end) {
        return END_OF_INPUT;
    }
    if (!opened) {
        return END_OF_INPUT;
    }
    if (consumed == file_size) {
        return END_OF_INPUT;
    }
    if (buffer_position < buffer_length) {
        auto const character = static_cast<std::uint8_t>(buffer[buffer_position]);
        buffer_position += 1;
        consumed += 1;
        return character;
    }
    if (buffer == nullptr) {
        buffer = std::make_unique_for_overwrite<char[]>(CHUNK_SIZE);
    }
    file->seek(static_cast<std::int64_t>(chunk_offset), SeekOrigin::begin);
    auto const remaining = file_size - static_cast<std::int64_t>(chunk_offset);
    auto const length = remaining < CHUNK_SIZE ? remaining : CHUNK_SIZE;
    auto const count = file->read(buffer.get(), static_cast<std::size_t>(length), 1);
    if (count != 1) {
        at_end = true;
        return END_OF_INPUT;
    }
    auto const previous = consumed;
    auto const offset = previous - static_cast<std::int64_t>(chunk_offset);
    buffer_position = static_cast<std::uint64_t>(offset);
    buffer_length = static_cast<std::uint64_t>(length);
    chunk_offset += static_cast<std::uint64_t>(length);
    auto const character = static_cast<std::uint8_t>(buffer[offset]);
    consumed = previous + 1;
    buffer_position = static_cast<std::uint64_t>(offset + 1);
    return character;
}

void BufferedTextReader::unread_character() {
    auto const previous = consumed;
    auto const reduced = previous - 1;
    if (reduced < 0) {
        return;
    }
    consumed = reduced;
    if (buffer_position != 0) {
        buffer_position -= 1;
        return;
    }
    buffer_length = 0;
    chunk_offset = static_cast<std::uint64_t>(reduced);
    if (static_cast<std::uint64_t>(reduced) < static_cast<std::uint64_t>(UNREAD_DISTANCE)) {
        return;
    }
    chunk_offset = static_cast<std::uint64_t>(previous - UNREAD_DISTANCE - 1);
}

void BufferedTextReader::read_line(std::string& line) {
    line.clear();
    auto character = read_character();
    if (character == END_OF_INPUT) {
        return;
    }
    std::array<char, LINE_CHUNK_SIZE> chunk;
    std::size_t count = 0;
    while (true) {
        auto const high = static_cast<std::uint32_t>(character) << 24;
        if (high == 0x0d000000 || high == 0x0a000000) {
            auto const other = high == 0x0d000000 ? 0x0a : 0x0d;
            auto const next = read_character();
            if (next != END_OF_INPUT && (next & 0xff) != other) {
                unread_character();
            }
            break;
        }
        if (count == chunk.size()) {
            line.insert(line.size(), chunk.data(), count);
            count = 0;
        }
        chunk[count] = static_cast<char>(character);
        count += 1;
        character = read_character();
        if (character == END_OF_INPUT) {
            break;
        }
    }
    if (count != 0) {
        line.insert(line.size(), chunk.data(), count);
    }
}

}
