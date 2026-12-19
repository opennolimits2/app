#include "engine/chunked_file.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file_cannot_open_file_error.hpp"
#include "engine/chunked_file_cannot_read_data_error.hpp"
#include "engine/chunked_file_cannot_write_data_error.hpp"
#include "engine/chunked_file_file_error.hpp"
#include "engine/chunked_file_invalid_data_error.hpp"
#include "engine/chunked_file_invalid_file_format_error.hpp"
#include "engine/system.hpp"
#include "engine/wide_string.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace engine {

namespace {

constexpr std::uint32_t PADDING_BLOCK_SIZE = 0x10;
constexpr std::size_t COLOR_CHANNEL_COUNT = 3;
constexpr std::int64_t CHUNK_HEADER_SIZE_FIELD = 4;

}

ErrorObjectReference ChunkedFile::wrapped_file_error(File* file, ErrorObject const& cause) {
    return ErrorObjectReference{new ChunkedFileFileError(file->path(), cause)};
}

void ChunkedFile::skip_wide_texts(File* file, std::int32_t count) {
    for (std::int32_t index = 0; index < count; ++index) {
        read_wide_text(file, nullptr);
    }
}

void ChunkedFile::write_empty_wide_texts(File* file, std::int32_t count) {
    for (std::int32_t index = 0; index < count; ++index) {
        write_wide_text(file, nullptr);
    }
}

std::uint32_t ChunkedFile::read_element_count(File* file) {
    auto const count = read_uint32(file);
    if (count >= INT32_MAX) {
        throw_invalid_data(nullptr);
    }
    return count;
}

std::uint16_t ChunkedFile::read_wide_character(File* file) {
    std::uint16_t character;
    if (!file->read_uint16_big_endian(character)) {
        throw_cannot_read_data();
    }
    return character;
}

void ChunkedFile::skip_wide_text(File* file) {
    while (read_wide_character(file) != 0) {
    }
}

void ChunkedFile::read_wide_characters(File* file, VStringW* text) {
    for (auto character = read_wide_character(file); character != 0; character = read_wide_character(file)) {
        text->append_character(character);
    }
}

void ChunkedFile::write_text(File* file, char const* text) {
    if (text == nullptr) {
        if (!file->write_byte(0)) {
            throw_cannot_write_data();
        }
        return;
    }
    if (file->write(text, std::strlen(text) + 1, 1) != 1) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_uint8(File* file, std::uint8_t value) {
    if (!file->write_byte(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_string(File* file, std::string const& text) {
    if (file->write(text.data(), text.size() + 1, 1) != 1) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_wide_text(File* file, wchar_t const* text) {
    if (text == nullptr) {
        if (!file->write_uint16_big_endian(0)) {
            throw_cannot_write_data();
        }
        return;
    }
    for (auto const* cursor = text;; ++cursor) {
        auto const character = *cursor;
        if (!file->write_uint16_big_endian(static_cast<std::uint16_t>(character))) {
            throw_cannot_write_data();
        }
        if (character == 0) {
            return;
        }
    }
}

void ChunkedFile::write_uint16(File* file, std::uint16_t value) {
    if (!file->write_uint16_big_endian(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_unicode_string(File* file, std::string const& text) {
    TempStringTemplate<256> wide;
    wide.assign_utf8_string(text);
    write_wide_text(file, wide.characters);
}

void ChunkedFile::write_path(File* file, FilePath const* path) {
    if (path == nullptr) {
        write_wide_text(file, nullptr);
        return;
    }
    TempStringTemplate<256> wide;
    wide.assign_utf8_string(path->text);
    write_wide_text(file, wide.characters);
}

void ChunkedFile::write_vector3(File* file, Vector3<float> const& vector) {
    if (!file->write_float_big_endian(vector.x) || !file->write_float_big_endian(vector.y) || !file->write_float_big_endian(vector.z)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_float(File* file, float value) {
    if (!file->write_float_big_endian(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_matrix4x4(File* file, Matrix4x4<float> const& matrix) {
    for (auto const& column : matrix.columns) {
        for (auto const component : {column.x, column.y, column.z, column.w}) {
            if (!file->write_float_big_endian(component)) {
                throw_cannot_write_data();
            }
        }
    }
}

void ChunkedFile::write_color(File* file, PackedColor color) {
    if (file->write(&color, 1, COLOR_CHANNEL_COUNT) != COLOR_CHANNEL_COUNT) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_bytes(File* file, std::uint32_t size, void const* bytes) {
    if (file->write(bytes, 1, size) != size) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_uint32(File* file, std::uint32_t value) {
    if (!file->write_uint32_big_endian(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_padding(File* file, std::uint32_t size) {
    static constexpr std::array<std::byte, PADDING_BLOCK_SIZE> ZEROS{};
    for (auto remaining = size; remaining != 0;) {
        auto const block = std::min(remaining, PADDING_BLOCK_SIZE);
        if (file->write(ZEROS.data(), 1, block) != block) {
            throw_cannot_write_data();
        }
        remaining -= block;
    }
}

void ChunkedFile::write_bool(File* file, bool value) {
    if (!file->write_byte(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::write_double(File* file, double value) {
    if (!file->write_double_big_endian(value)) {
        throw_cannot_write_data();
    }
}

void ChunkedFile::read_unicode_string(File* file, std::string& text) {
    TempStringTemplate<256> wide;
    read_wide_characters(file, &wide);
    wide.get_utf8_text(text);
}

void ChunkedFile::read_string(File* file, std::string* text) {
    if (text == nullptr) {
        for (;;) {
            auto const character = file->read_byte();
            if (character == -1) {
                throw_cannot_read_data();
            }
            if ((character & 0xff) == 0) {
                return;
            }
        }
    }
    text->clear();
    for (;;) {
        auto const character = file->read_byte();
        if (character == -1) {
            throw_cannot_read_data();
        }
        if ((character & 0xff) == 0) {
            return;
        }
        text->push_back(static_cast<char>(character));
    }
}

std::uint8_t ChunkedFile::read_uint8(File* file) {
    auto const value = file->read_byte();
    if (value == -1) {
        throw_cannot_read_data();
    }
    return static_cast<std::uint8_t>(value);
}

void ChunkedFile::read_wide_text(File* file, VStringW* text) {
    if (text == nullptr) {
        skip_wide_text(file);
        return;
    }
    text->resize(0);
    read_wide_characters(file, text);
}

std::uint16_t ChunkedFile::read_uint16(File* file) {
    std::uint16_t value;
    if (!file->read_uint16_big_endian(value)) {
        throw_cannot_read_data();
    }
    return value;
}

void ChunkedFile::read_path(File* file, FilePath* path) {
    if (path == nullptr) {
        skip_wide_text(file);
        return;
    }
    TempStringTemplate<256> wide;
    read_wide_characters(file, &wide);
    auto const text = wide.utf8_text();
    path->set_text(text.c_str());
}

Vector3<float> ChunkedFile::read_vector3(File* file) {
    auto const x = read_float(file);
    auto const y = read_float(file);
    auto const z = read_float(file);
    return {.x = x, .y = y, .z = z};
}

float ChunkedFile::read_float(File* file) {
    float value;
    if (!file->read_float_big_endian(value)) {
        throw_cannot_read_data();
    }
    return value;
}

Matrix4x4<float> ChunkedFile::read_matrix4x4(File* file) {
    Matrix4x4<float> matrix;
    for (auto& column : matrix.columns) {
        column.x = read_float(file);
        column.y = read_float(file);
        column.z = read_float(file);
        column.w = read_float(file);
    }
    return matrix;
}

PackedColor ChunkedFile::read_color(File* file) {
    PackedColor color;
    if (file->read(&color, 1, COLOR_CHANNEL_COUNT) != COLOR_CHANNEL_COUNT) {
        throw_cannot_read_data();
    }
    color.set_alpha(0xff);
    return color;
}

void ChunkedFile::read_bytes(File* file, std::uint32_t size, void* bytes) {
    if (file->read(bytes, 1, size) != size) {
        throw_cannot_read_data();
    }
}

std::uint32_t ChunkedFile::read_uint32(File* file) {
    std::uint32_t value;
    if (!file->read_uint32_big_endian(value)) {
        throw_cannot_read_data();
    }
    return value;
}

void ChunkedFile::skip(File* file, std::uint32_t size) {
    if (!file->seek(size, SeekOrigin::current)) {
        throw_cannot_read_data();
    }
}

bool ChunkedFile::read_bool(File* file) {
    auto const value = file->read_byte();
    if (value == -1) {
        throw_cannot_read_data();
    }
    return (value & 0xff) != 0;
}

double ChunkedFile::read_double(File* file) {
    double value;
    if (!file->read_double_big_endian(value)) {
        throw_cannot_read_data();
    }
    return value;
}

void ChunkedFile::write_chunk(ChunkedFileChunk const* chunk, File* file) {
    if (!file->write_uint32_big_endian(chunk->identifier())) {
        throw_cannot_write_data();
    }
    auto const start = file->tell();
    if (!file->write_uint32_big_endian(0)) {
        throw_cannot_write_data();
    }
    chunk->write(file);
    for (std::uint32_t index = 0;;) {
        ChunkedFileChunkOwner owner;
        auto* sub_chunk = chunk->sub_chunk(file, index, &owner);
        if (sub_chunk == nullptr) {
            break;
        }
        write_chunk(sub_chunk, file);
        chunk->sub_chunk_written(sub_chunk);
        ++index;
    }
    auto const end = file->tell();
    file->seek(start, SeekOrigin::begin);
    auto const size = end - start - CHUNK_HEADER_SIZE_FIELD;
    ASSERT(size >= 0 && size <= UINT32_MAX);
    if (!file->write_uint32_big_endian(static_cast<std::uint32_t>(size))) {
        throw_cannot_write_data();
    }
    file->seek(end, SeekOrigin::begin);
}

void ChunkedFile::throw_cannot_write_data() {
    throw ChunkedFileCannotWriteDataError(System::take_last_error().c_str());
}

void ChunkedFile::throw_cannot_read_data_message(char const* message) {
    throw ChunkedFileCannotReadDataError(message);
}

void ChunkedFile::throw_cannot_read_data() {
    throw ChunkedFileCannotReadDataError(System::take_last_error().c_str());
}

void ChunkedFile::throw_invalid_file_format(char const* message) {
    throw ChunkedFileInvalidFileFormatError(message);
}

void ChunkedFile::throw_invalid_data(char const* message) {
    throw ChunkedFileInvalidDataError(message);
}

void ChunkedFile::read_chunk(ChunkedFileChunk* chunk, File* file, std::uint32_t size) {
    auto const start = file->tell();
    chunk->read(file);
    while (file->tell() - start < static_cast<std::int64_t>(size)) {
        std::uint32_t sub_identifier;
        if (!file->read_uint32_big_endian(sub_identifier)) {
            throw_cannot_read_data();
        }
        std::uint32_t sub_size;
        if (!file->read_uint32_big_endian(sub_size)) {
            throw_cannot_read_data();
        }
        ChunkedFileChunkOwner owner;
        auto* sub_chunk = chunk->create_sub_chunk(file, sub_identifier, sub_size, &owner);
        if (sub_chunk != nullptr) {
            read_chunk(sub_chunk, file, sub_size);
            chunk->sub_chunk_read(sub_chunk);
        } else if (!file->seek(sub_size, SeekOrigin::current)) {
            throw_cannot_read_data();
        }
    }
    if (file->tell() - start != static_cast<std::int64_t>(size)) {
        throw_invalid_file_format(nullptr);
    }
    chunk->read_finished(file);
}

ErrorObjectReference ChunkedFile::save(ChunkedFileChunk const* root, File* file) {
    auto const already_open = file->is_opened_for_reading_and_writing() || file->is_opened_for_writing();
    if (!already_open && !file->open_for_writing()) {
        ChunkedFileCannotOpenFileError const cause{System::take_last_error().c_str()};
        return wrapped_file_error(file, cause);
    }
    ErrorObjectReference result;
    try {
        write_chunk(root, file);
    } catch (ErrorObject& thrown) {
        result = wrapped_file_error(file, thrown);
    }
    if (already_open) {
        file->flush();
    } else {
        file->close();
    }
    return result;
}

ErrorObjectReference ChunkedFile::open_failure(File* file) {
    ChunkedFileCannotOpenFileError const cause{System::take_last_error().c_str()};
    return wrapped_file_error(file, cause);
}

ErrorObjectReference ChunkedFile::failure_from_current_exception(File* file) {
    try {
        throw;
    } catch (ErrorObject& thrown) {
        return wrapped_file_error(file, thrown);
    }
}

ErrorObjectReference ChunkedFile::load(ChunkedFileChunk* root, File* file) {
    if (!file->open_for_reading()) {
        return open_failure(file);
    }
    ErrorObjectReference result;
    try {
        std::uint32_t identifier;
        if (!file->read_uint32_big_endian(identifier)) {
            throw_cannot_read_data();
        }
        std::uint32_t size;
        if (!file->read_uint32_big_endian(size)) {
            throw_cannot_read_data();
        }
        if (identifier != root->identifier()) {
            throw_invalid_file_format(nullptr);
        }
        read_chunk(root, file, size);
    } catch (...) {
        result = failure_from_current_exception(file);
    }
    file->close();
    return result;
}

}
