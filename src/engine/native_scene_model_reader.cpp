#include "engine/native_scene_model_reader.hpp"

#include "engine/allege.hpp"
#include "engine/chunked_file.hpp"
#include "engine/file_path.hpp"
#include "engine/light.hpp"
#include "engine/material.hpp"
#include "engine/scene_camera_chunk.hpp"
#include "engine/scene_light_chunk.hpp"
#include "engine/scene_lightmaps_chunk.hpp"
#include "engine/scene_materials_chunk.hpp"
#include "engine/scene_meshes_chunk.hpp"
#include "engine/scene_model_chunks.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/scene_nodes_chunk.hpp"

#include <cstdint>
#include <memory>
#include <vector>

namespace engine {
namespace {
constexpr std::uint32_t MATERIALS_IDENTIFIER = 0x4d415453;

constexpr std::uint32_t NODES_IDENTIFIER = 0x4e4f4453;

constexpr std::uint8_t MAJOR_VERSION = 0;

constexpr std::uint8_t MINOR_VERSION = 3;
}

NativeSceneModelReader::NativeSceneModelReader(Model* scene_model) : material_identifiers(std::make_shared<MaterialIdentifiers>()) {
    model = IntrusivePointer<Model>::retained(scene_model);
}

NativeSceneModelReader::~NativeSceneModelReader() {
    material_identifiers.reset();
}

std::uint32_t NativeSceneModelReader::identifier() const {
    return 0x4e4c5343;
}

void NativeSceneModelReader::write(File* file) const {
    ChunkedFile::write_uint8(file, MAJOR_VERSION);
    ChunkedFile::write_uint8(file, MINOR_VERSION);
    ChunkedFile::write_uint8(file, 0);
    ChunkedFile::write_uint8(file, 0);
}

void NativeSceneModelReader::read(File* file) {
    auto const first = ChunkedFile::read_uint8(file);
    auto const second = ChunkedFile::read_uint8(file);
    ChunkedFile::read_uint8(file);
    ChunkedFile::read_uint8(file);
    if (first == 0 || second == MINOR_VERSION) {
        return;
    }
    ChunkedFile::throw_invalid_data("Unknown scene version");
}

ChunkedFileChunk* NativeSceneModelReader::sub_chunk(File*, std::uint32_t index, ChunkedFileChunkOwner* owner) const {
    auto* const scene = model.get();
    std::vector<Node*> cameras;
    std::vector<Node*> lights;
    auto const count = static_cast<std::int32_t>(scene->node_count());
    for (std::int32_t position = 0; position < count; ++position) {
        auto* const node = scene->node_at(position);
        if (node->camera_transform != nullptr) {
            cameras.push_back(node);
        } else if (node->light != nullptr) {
            lights.push_back(node);
        }
    }
    ASSERT(cameras.size() < UINT32_MAX);

    ASSERT(lights.size() < UINT32_MAX);

    auto const camera_count = static_cast<std::uint32_t>(cameras.size());
    auto const total = camera_count + static_cast<std::uint32_t>(lights.size());
    if (index == 0) {
        *owner = std::make_unique<SceneMaterialsChunk>(scene, material_identifiers);
    } else if (camera_count >= index) {
        *owner = std::make_unique<SceneCameraChunk>(scene, cameras[index - 1]);
    } else if (total >= index) {
        *owner = std::make_unique<SceneLightChunk>(scene, lights[index - 1 - camera_count]);
    } else if (index == total + 1) {
        *owner = std::make_unique<SceneMeshesChunk>(scene);
    } else if (index == total + 2) {
        *owner = std::make_unique<SceneNodesChunk>(scene, 1);
    } else if (index == total + 3) {
        *owner = std::make_unique<SceneLightmapsChunk>(scene);
    }
    return owner->get();
}

ChunkedFileChunk* NativeSceneModelReader::create_sub_chunk(File*, std::uint32_t identifier, std::uint32_t, ChunkedFileChunkOwner* owner) {
    auto* const scene = model.get();
    if (identifier == LIGHTMAPS_IDENTIFIER) {
        *owner = std::make_unique<SceneLightmapsChunk>(scene);
        return owner->get();
    }
    if (identifier == MATERIALS_IDENTIFIER) {
        *owner = std::make_unique<SceneMaterialsChunk>(scene, material_identifiers);
        return owner->get();
    }
    if (identifier == CAMERA_IDENTIFIER) {
        auto node = create_node();
        {
            auto transform = create_camera_transform();
            node->set_camera_transform(transform);
        }
        scene->add_node(node.get());
        *owner = std::make_unique<SceneCameraChunk>(scene, node.get());
        return owner->get();
    }
    if (identifier == LIGHT_IDENTIFIER) {
        auto node = create_node();
        {
            auto light = make_default_light();
            node->set_light(light);
        }
        scene->add_node(node.get());
        *owner = std::make_unique<SceneLightChunk>(scene, node.get());
        return owner->get();
    }
    if (identifier == NODES_IDENTIFIER) {
        *owner = std::make_unique<SceneNodesChunk>(scene, 0);
        return owner->get();
    }
    if (identifier == MESHES_IDENTIFIER) {
        *owner = std::make_unique<SceneMeshesChunk>(scene);
        return owner->get();
    }
    return owner->get();
}

void NativeSceneModelReader::read_finished(File* file) {
    FilePath directory;
    file->path().get_directory(directory);
    auto* const scene = model.get();
    scene->source_path.assign(directory);
    if (material_identifiers == nullptr || scene->materials.empty()) {
        return;
    }
    for (auto const& material : scene->materials) {
        auto const found = material_identifiers->lightmap_by_material.find(material.get());
        if (found == material_identifiers->lightmap_by_material.end()) {
            continue;
        }
        auto const lightmap_number = found->second;
        if (lightmap_number == 0) {
            continue;
        }
        if (lightmap_number > static_cast<std::uint32_t>(scene->lightmap_count())) {
            continue;
        }
        auto lightmap = scene->lightmap_reference(static_cast<std::int32_t>(lightmap_number - 1));
        static_cast<Material*>(material.get())->set_lightmap(lightmap.get());
    }
}
}
