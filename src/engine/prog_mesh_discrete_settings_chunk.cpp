#include "engine/prog_mesh_discrete_settings_chunk.hpp"

#include "engine/chunked_file.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/render_object.hpp"

#include <cstdint>

namespace engine {
namespace {
constexpr std::uint32_t DISCRETE_SETTINGS_PADDING = 0x1f;
}

ProgMeshDiscreteSettingsChunk::ProgMeshDiscreteSettingsChunk(ProgMeshObject* new_object) {
    object = new_object;
}

ProgMeshDiscreteSettingsChunk::~ProgMeshDiscreteSettingsChunk() {

}

std::uint32_t ProgMeshDiscreteSettingsChunk::identifier() const {
    return 0x504d4443;
}

void ProgMeshDiscreteSettingsChunk::write(File* file) const {
    ChunkedFile::write_bool(file, object->discrete_levels);
    ChunkedFile::write_padding(file, DISCRETE_SETTINGS_PADDING);
}

void ProgMeshDiscreteSettingsChunk::read(File* file) {
    auto const discrete = ChunkedFile::read_bool(file);
    ChunkedFile::skip(file, DISCRETE_SETTINGS_PADDING);
    object->set_discrete_levels(discrete);
}
}
