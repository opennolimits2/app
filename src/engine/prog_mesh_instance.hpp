#pragma once

#include "engine/moving_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>

namespace engine {

struct ProgMeshIndexBuffer;
struct ProgMeshIndexList;
struct ProgMeshObject;
struct ViewState;

struct ProgMeshInstance : MovingObject {
    ProgMeshInstance(ProgMeshObject* mesh, Model* model, GameObjectFlag const* construction_flags);
    ~ProgMeshInstance() override;

    IntrusivePointer<ProgMeshObject> prog_mesh;
    std::unique_ptr<ProgMeshIndexBuffer> const* render_list = nullptr;
    std::int32_t level = 0;
    std::int32_t level_of_detail_frame = 0;
    bool discrete_levels = false;

    std::unique_ptr<ProgMeshIndexBuffer> const* select_discrete_render_list(ViewState const* view);
    std::unique_ptr<ProgMeshIndexList> const* select_continuous_render_list(ViewState const* view);
};

}
