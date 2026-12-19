#include "engine/prog_mesh_dist_settings_chunk.hpp"

#include "engine/chunked_file.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t DISTANCE_SETTINGS_VERSION = 5;
}

ProgMeshDistSettingsChunk::ProgMeshDistSettingsChunk(ProgMeshObject* new_object) {
    object = new_object;
}

ProgMeshDistSettingsChunk::~ProgMeshDistSettingsChunk() {

}

std::uint32_t ProgMeshDistSettingsChunk::identifier() const {
    return 0x504d4453;
}

void ProgMeshDistSettingsChunk::write(File* file) const {
    ChunkedFile::write_uint32(file, DISTANCE_SETTINGS_VERSION);
    auto const count = object->distance_level_count;
    for (std::int32_t position = 0; position != 5; ++position) {
        ChunkedFile::write_bool(file, count > position);
        ChunkedFile::write_uint32(file, static_cast<std::uint32_t>(object->distance_levels[static_cast<std::size_t>(position)].level));
        ChunkedFile::write_float(file, object->distance_levels[static_cast<std::size_t>(position)].distance);
    }
}

void ProgMeshDistSettingsChunk::read(File* file) {
    auto const count = static_cast<std::int32_t>(ChunkedFile::read_uint32(file));
    object->reset_distance_levels();
    if (count < 1) {
        return;
    }
    for (auto remaining = count; remaining != 0; --remaining) {
        auto const present = ChunkedFile::read_bool(file);
        auto const level = ChunkedFile::read_uint32(file);
        auto const distance = ChunkedFile::read_float(file);
        if (present) {
            object->add_distance_level(static_cast<std::int32_t>(level), distance);
        }
    }
}
}
