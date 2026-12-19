#pragma once

#include "nolimits/creation_mesh_builder.hpp"
#include "nolimits/final_render_resources.hpp"

#include <array>
#include <cstddef>

namespace nolimits {

struct ScopedCreationMeshBuilder {
    CreationMeshBuilder storage;
    CreationMeshBuilder* builder = &storage;

    ScopedCreationMeshBuilder() = default;
    ScopedCreationMeshBuilder(ScopedCreationMeshBuilder const&) = delete;
    ScopedCreationMeshBuilder& operator=(ScopedCreationMeshBuilder const&) = delete;
};

}
