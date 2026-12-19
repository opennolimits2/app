#include "engine/prog_mesh_file.hpp"

#include "engine/chunked_file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/moving_object.hpp"
#include "engine/native_scene_model_reader.hpp"
#include "engine/prog_mesh_check_scene_callback.hpp"
#include "engine/prog_mesh_collapse_chunk.hpp"
#include "engine/prog_mesh_creation_node_object.hpp"
#include "engine/prog_mesh_discrete_settings_chunk.hpp"
#include "engine/prog_mesh_dist_settings_chunk.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/prog_meshes_chunk.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace engine {

namespace {

constexpr std::uint32_t NATIVE_SCENE_IDENTIFIER = 0x4e4c5343;
constexpr std::uint32_t COLLAPSE_IDENTIFIER = 0x504d434c;
constexpr std::uint32_t DISCRETE_SETTINGS_IDENTIFIER = 0x504d4443;
constexpr std::uint32_t DISTANCE_SETTINGS_IDENTIFIER = 0x504d4453;
constexpr std::uint32_t MESHES_IDENTIFIER = 0x504d5348;
constexpr std::uint32_t SCENE_INDEX = 0;
constexpr std::uint32_t MESHES_INDEX = 1;
constexpr std::uint32_t COLLAPSE_INDEX = 2;
constexpr std::uint32_t DISTANCE_SETTINGS_INDEX = 3;
constexpr std::uint32_t DISCRETE_SETTINGS_INDEX = 4;

}

ChunkedFileChunkOwner ProgMeshFile::create_scene_chunk() const {
    return std::make_unique<NativeSceneModelReader>(object->model.get());
}

ChunkedFileChunkOwner ProgMeshFile::create_meshes_chunk() const {
    return std::make_unique<ProgMeshesChunk>(job_state, object);
}

ChunkedFileChunkOwner ProgMeshFile::create_collapse_chunk() const {
    return std::make_unique<ProgMeshCollapseChunk>(object);
}

ChunkedFileChunkOwner ProgMeshFile::create_distance_settings_chunk() const {
    return std::make_unique<ProgMeshDistSettingsChunk>(object);
}

ChunkedFileChunkOwner ProgMeshFile::create_discrete_settings_chunk() const {
    return std::make_unique<ProgMeshDiscreteSettingsChunk>(object);
}

std::uint32_t ProgMeshFile::identifier() const {
    return 0x4e4c504d;
}

void ProgMeshFile::write(File* file) const {
    ChunkedFile::write_uint8(file, 0);
    ChunkedFile::write_uint8(file, 1);
    ChunkedFile::write_uint8(file, 0);
    ChunkedFile::write_uint8(file, 0);
}

void ProgMeshFile::read(File* file) {
    auto const first = ChunkedFile::read_uint8(file);
    auto const second = ChunkedFile::read_uint8(file);
    ChunkedFile::read_uint8(file);
    ChunkedFile::read_uint8(file);
    if (first != 0 && second != 1) {
        ChunkedFile::throw_cannot_read_data_message("Unknown file version");
    }
}

ChunkedFileChunk* ProgMeshFile::create_sub_chunk(File* file, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    switch (identifier) {
    case NATIVE_SCENE_IDENTIFIER: {
        if (object->model != nullptr) {
            ChunkedFile::throw_cannot_read_data_message("multiple Scene chunks present");
        }
        IntrusivePointer<Model> local_model(new Model());
        object->set_model(local_model.get());
        *owner = create_scene_chunk();
        break;
    }
    case COLLAPSE_IDENTIFIER:
        *owner = create_collapse_chunk();
        break;
    case DISCRETE_SETTINGS_IDENTIFIER:
        *owner = create_discrete_settings_chunk();
        break;
    case DISTANCE_SETTINGS_IDENTIFIER:
        *owner = create_distance_settings_chunk();
        break;
    case MESHES_IDENTIFIER: {
        auto* const model = object->model.get();
        if (model == nullptr) {
            ChunkedFile::throw_cannot_read_data_message("Scene chunk not present");
        }
        if (callback != nullptr) {
            callback->check_scene(model, file->path());
        }
        *owner = create_meshes_chunk();
        break;
    }
    default:
        break;
    }
    return owner->get();
}

ChunkedFileChunk* ProgMeshFile::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    switch (index) {
    case SCENE_INDEX:
        *owner = create_scene_chunk();
        break;
    case MESHES_INDEX:
        *owner = create_meshes_chunk();
        break;
    case COLLAPSE_INDEX:
        *owner = create_collapse_chunk();
        break;
    case DISTANCE_SETTINGS_INDEX:
        *owner = create_distance_settings_chunk();
        break;
    case DISCRETE_SETTINGS_INDEX:
        *owner = create_discrete_settings_chunk();
        break;
    default:
        break;
    }
    return owner->get();
}

void ProgMeshFile::read_finished(File*) {
    auto* const model = object->model.get();
    auto const node_total = static_cast<std::int32_t>(model->node_count());
    for (std::int32_t node_position = 0; node_position < node_total; ++node_position) {
        auto node = model->node_reference(node_position);
        if (callback != nullptr && callback->check_node(node.get(), model) == 0) {
            continue;
        }
        auto* const owner = node->owner.get();
        if (owner == nullptr) {
            continue;
        }
        auto* const mesh_object = owner->mesh.get();
        if (mesh_object == nullptr) {
            continue;
        }
        auto const mesh = IntrusivePointer<RefObject>::retained(mesh_object);
        auto const mesh_position = model->mesh_index(static_cast<MeshBase const*>(mesh_object));
        if (mesh_position < 0) {
            ChunkedFile::throw_cannot_read_data_message("Invalid mesh node count");
        }
        auto* const owner_object = object;
        if (static_cast<std::size_t>(static_cast<std::uint32_t>(mesh_position)) >= owner_object->groups.size()) {
            ChunkedFile::throw_cannot_read_data_message("Invalid mesh node count");
        }
        auto* const group = owner_object->groups[static_cast<std::uint32_t>(mesh_position)].get();
        auto const node_flags = owner_object->flags | GameObjectFlag::child_object;
        auto* const creation_node = new ProgMeshCreationNodeObject(group, node.get(), &node_flags, owner_object);
        IntrusivePointer<RefObject> creation_reference(creation_node);
        owner_object->add_child(creation_node);
    }
    object->shrink_to_fit();
}

ProgMeshFile::ProgMeshFile(JobState* new_job_state, ProgMeshObject* new_object, ProgMeshCheckSceneCallback* new_callback)
    : job_state(new_job_state), object(new_object), callback(new_callback) {}
}
