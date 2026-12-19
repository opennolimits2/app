#include "engine/scene_camera_chunk.hpp"

#include "engine/color.hpp"
#include "engine/linear_algebra.hpp"
#include "engine/scene_model_chunks.hpp"

#include <cstdint>
#include <string>

namespace engine {
namespace {
constexpr std::uint32_t CAMERA_TRAILING_COUNT = 4;
}

SceneCameraChunk::SceneCameraChunk(Model* new_model, Node* new_node) {
    model = IntrusivePointer<Model>::retained(new_model);
    node = IntrusivePointer<Node>::retained(new_node);
}

SceneCameraChunk::~SceneCameraChunk() = default;

std::uint32_t SceneCameraChunk::identifier() const {
    return CAMERA_IDENTIFIER;
}

void SceneCameraChunk::write(File* file) const {
    ChunkedFile::write_string(file, node->name);
    Matrix4x3rm<float> transform = node->camera_transform != nullptr ? *node->camera_transform : Matrix4x3rm<float>::identity();
    Matrix4x4<float> converted;
    convert_to_matrix4x4(transform, converted);
    ChunkedFile::write_matrix4x4(file, converted);
    for (std::uint32_t position = 0; position != CAMERA_TRAILING_COUNT; ++position) {
        ChunkedFile::write_uint32(file, 0);
    }
}

void SceneCameraChunk::read(File* file) {
    ChunkedFile::read_string(file, &node->name);
    auto const matrix = ChunkedFile::read_matrix4x4(file);
    auto* const camera = node->camera_transform.get();
    if (camera != nullptr) {
        Matrix4x3rm<float> converted;
        convert_to_matrix4x3rm(matrix, converted);
        *camera = converted;
    }
    for (std::uint32_t position = 0; position != CAMERA_TRAILING_COUNT; ++position) {
        ChunkedFile::read_uint32(file);
    }
}
}
