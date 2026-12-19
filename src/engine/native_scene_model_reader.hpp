#pragma once

#include "engine/chunked_file.hpp"
#include "engine/file.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/lightwave/lightwave_object_loader.hpp"
#include "engine/lightwave/lightwave_scene.hpp"
#include "engine/scene_model.hpp"

#include <array>
#include <cstdint>
#include <memory>

namespace engine {
struct MaterialIdentifiers;

struct NativeSceneModelReader : ChunkedFile {
    IntrusivePointer<Model> model;
    std::shared_ptr<MaterialIdentifiers> material_identifiers;

    explicit NativeSceneModelReader(Model* scene_model);
    NativeSceneModelReader(NativeSceneModelReader const&) = delete;
    NativeSceneModelReader& operator=(NativeSceneModelReader const&) = delete;
    ~NativeSceneModelReader() override;

    std::uint32_t identifier() const override;
    void write(File* file) const override;
    void read(File* file) override;
    ChunkedFileChunk* create_sub_chunk(File* file, std::uint32_t sub_identifier, std::uint32_t size, ChunkedFileChunkOwner* owner) override;
    ChunkedFileChunk* sub_chunk(File* file, std::uint32_t index, ChunkedFileChunkOwner* owner) const override;
    void read_finished(File* file) override;
};
}
