#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/matrix.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>

namespace engine {
struct File;
struct JobState;
struct Model;
struct MovingObject;
struct ProgMeshCreation;
}

namespace nolimits {

enum class MeshVariantOption {
    body = 1,
    car = 2,
    skinned = 3,
};

struct ProgMeshCreationHandle {
    std::unique_ptr<engine::ProgMeshCreation> creation;
    engine::IntrusivePointer<engine::MovingObject> object;
    engine::FilePath path_value;
    bool verbose = false;

    explicit ProgMeshCreationHandle(bool verbose_logging);
    ~ProgMeshCreationHandle();
    bool begin(engine::JobState* job_state, engine::FilePath const* path, MeshVariantOption variant, bool static_object, engine::Matrix4x3rm<float> const* transform);
    bool advance();
    bool prepare_levels(engine::JobState* job_state, engine::FilePath const* path);
    bool write(engine::JobState* job_state, engine::File* file) const;

    engine::FilePath& path() {
        return path_value;
    }

private:
    static void prepare_materials(engine::Model* model, MeshVariantOption variant);
};
}
