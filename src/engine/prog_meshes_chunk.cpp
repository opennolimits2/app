#include "engine/prog_meshes_chunk.hpp"

#include "engine/chunked_file.hpp"
#include "engine/job_state.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/prog_mesh_sub_object_chunk.hpp"
#include "engine/render_object.hpp"

#include <cstdint>
#include <memory>

namespace engine {
ProgMeshesChunk::ProgMeshesChunk(JobState* new_job_state, ProgMeshObject* new_object) {
    job_state = new_job_state;
    object = new_object;
}

ProgMeshesChunk::~ProgMeshesChunk() {

}

std::uint32_t ProgMeshesChunk::identifier() const {
    return 0x504d5348;
}

ChunkedFileChunk* ProgMeshesChunk::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    if (identifier != 0x504d534f) {
        return owner->get();
    }
    *owner = std::make_unique<ProgMeshSubObjectChunk>(job_state, object, nullptr);
    return owner->get();
}

ChunkedFileChunk* ProgMeshesChunk::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    if (index >= object->groups.size()) {
        return owner->get();
    }
    auto* const group = object->groups[index].get();
    *owner = std::make_unique<ProgMeshSubObjectChunk>(job_state, object, group);
    return owner->get();
}
}
