#pragma once

#include "engine/color.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix4x4.hpp"
#include "engine/v_string_w.hpp"
#include "engine/vector.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
struct ChunkedFileChunk;

using ChunkedFileChunkOwner = std::unique_ptr<ChunkedFileChunk>;

struct ChunkedFileChunk {
    virtual ~ChunkedFileChunk() = default;
    virtual std::uint32_t identifier() const = 0;
    virtual void write(File* file) const;
    virtual void read(File* file);
    virtual ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner);
    virtual ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const;
    virtual void sub_chunk_read(ChunkedFileChunk* sub);
    virtual void sub_chunk_written(ChunkedFileChunk* sub) const;
    virtual void read_finished(File* file);

protected:
    static constexpr std::size_t MAXIMUM_TABLE_ENTRY_COUNT = 0xfffffffe;

    static constexpr std::uint32_t chunk_identifier(char const (&text)[5]) {
        return static_cast<std::uint32_t>(static_cast<unsigned char>(text[0])) << 24 |
               static_cast<std::uint32_t>(static_cast<unsigned char>(text[1])) << 16 |
               static_cast<std::uint32_t>(static_cast<unsigned char>(text[2])) << 8 | static_cast<std::uint32_t>(static_cast<unsigned char>(text[3]));
    }

    template <typename Value>
    static Value clamped_choice(Value value, Value largest) {
        return value > largest ? Value{} : value;
    }

    static std::uint32_t checked_count(std::size_t count, std::size_t limit);
    static ChunkedFileChunk* indexed_sub_chunk(std::initializer_list<ChunkedFileChunk*> candidates, std::uint32_t index);
    static ChunkedFileChunk* chunk_at(std::vector<std::unique_ptr<ChunkedFileChunk>> const& chunks, std::uint32_t& index);

    template <typename Chunk>
    static ChunkedFileChunk* append_new_chunk(std::vector<std::unique_ptr<ChunkedFileChunk>>& chunks, auto initialize) {
        if (chunks.size() >= std::size_t(INT32_MAX - 1)) {
            return nullptr;
        }
        auto created = std::make_unique<Chunk>();
        initialize(*created);
        return chunks.emplace_back(std::move(created)).get();
    }

    template <typename Chunk>
    static ChunkedFileChunk* append_new_chunk(std::vector<std::unique_ptr<ChunkedFileChunk>>& chunks) {
        return append_new_chunk<Chunk>(chunks, [](auto&) {});
    }

    template <typename Chunk>
    static ChunkedFileChunk* install_new_chunk(std::unique_ptr<ChunkedFileChunk>& owner, auto initialize) {
        if (owner != nullptr) {
            return nullptr;
        }
        auto created = std::make_unique<Chunk>();
        initialize(*created);
        owner = std::move(created);
        return owner.get();
    }

    template <typename Chunk>
    static ChunkedFileChunk* install_new_chunk(std::unique_ptr<ChunkedFileChunk>& owner) {
        return install_new_chunk<Chunk>(owner, [](auto&) {});
    }
};

struct ChunkedFile : ChunkedFileChunk {
    [[noreturn]] static void throw_cannot_read_data();
    [[noreturn]] static void throw_cannot_write_data();
    [[noreturn]] static void throw_cannot_read_data_message(char const* message);
    [[noreturn]] static void throw_invalid_file_format(char const* message);
    [[noreturn]] static void throw_invalid_data(char const* message);

    static void write_text(File* file, char const* text);
    static void write_uint8(File* file, std::uint8_t value);
    static void write_string(File* file, std::string const& text);
    static void write_wide_text(File* file, wchar_t const* text);
    static void write_uint16(File* file, std::uint16_t value);
    static void write_unicode_string(File* file, std::string const& text);
    static void write_path(File* file, FilePath const* path);
    static void write_vector3(File* file, Vector3<float> const& vector);
    static void write_float(File* file, float value);
    static void write_matrix4x4(File* file, Matrix4x4<float> const& matrix);
    static void write_color(File* file, PackedColor color);
    static void write_bytes(File* file, std::uint32_t size, void const* bytes);
    static void write_uint32(File* file, std::uint32_t value);
    static void write_padding(File* file, std::uint32_t size);
    static void write_bool(File* file, bool value);
    static void write_double(File* file, double value);

    static void read_unicode_string(File* file, std::string& text);
    static void read_string(File* file, std::string* text);
    static std::uint8_t read_uint8(File* file);
    static void read_wide_text(File* file, VStringW* text);
    static std::uint16_t read_uint16(File* file);
    static void read_path(File* file, FilePath* path);
    static Vector3<float> read_vector3(File* file);
    static float read_float(File* file);
    static Matrix4x4<float> read_matrix4x4(File* file);
    static PackedColor read_color(File* file);
    static void read_bytes(File* file, std::uint32_t size, void* bytes);
    static std::uint32_t read_uint32(File* file);
    static void skip(File* file, std::uint32_t size);
    static bool read_bool(File* file);
    static double read_double(File* file);
    static void skip_wide_texts(File* file, std::int32_t count);
    static void write_empty_wide_texts(File* file, std::int32_t count);
    static std::uint32_t read_element_count(File* file);

    static void write_chunk(ChunkedFileChunk const* chunk, File* file);
    static void read_chunk(ChunkedFileChunk* chunk, File* file, std::uint32_t size);
    static ErrorObjectReference load(ChunkedFileChunk* root, File* file);
    static ErrorObjectReference open_failure(File* file);
    static ErrorObjectReference failure_from_current_exception(File* file);
    static ErrorObjectReference save(ChunkedFileChunk const* root, File* file);

private:
    static ErrorObjectReference wrapped_file_error(File* file, ErrorObject const& cause);
    static std::uint16_t read_wide_character(File* file);
    static void skip_wide_text(File* file);
    static void read_wide_characters(File* file, VStringW* text);
};
}
