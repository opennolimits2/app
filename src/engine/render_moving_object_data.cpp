#include "engine/render_moving_object.hpp"

#include "engine/job_progress_step.hpp"
#include "engine/ref_object.hpp"

#include <cstddef>
#include <cstdint>

namespace engine {
RenderMovingObjectEntry const* RenderMovingObjectData::find_entry(RefObject const* key) const {
    for (auto const& entry : entries) {
        if (entry.mesh.get() == key) {
            return &entry;
        }
    }
    return nullptr;
}

RenderMovingObjectData::RenderMovingObjectData(JobState& job, ShaderFlag const* shader_flags, GameObjectFlag const* object_flags, Model* model_to_wrap)
    : model(IntrusivePointer<Model>::retained(model_to_wrap)), flags(*object_flags) {
    auto const mesh_count = model_to_wrap->mesh_count();
    entries.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(static_cast<std::int32_t>(mesh_count))));
    auto const count = static_cast<std::int32_t>(mesh_count);
    for (std::int32_t index = 0; index < count; ++index) {
        RenderMovingObjectEntry entry;
        entry.mesh = model_to_wrap->mesh_reference(index);
        auto mesh_shader_flags = *shader_flags;
        if (model_to_wrap->mesh_has_scaling(entry.mesh.get())) {
            mesh_shader_flags |= ShaderFlag::scaled;
        }
        auto const game_object_flags = *object_flags;
        auto const level_of_detail_flags = has_flag(game_object_flags, GameObjectFlag::fades_levels_of_detail)
                                               ? (game_object_flags & GameObjectFlag::fades_last_level_of_detail) | GameObjectFlag::fades_levels_of_detail
                                               : GameObjectFlag{};
        auto* const created = new RenderObject(level_of_detail_flags);
        entry.render_object.reset(created);
        auto built_flags = mesh_shader_flags & ~ShaderFlag::static_object;
        entry.render_object->construct_from_mesh(&job, &built_flags, model_to_wrap, entry.mesh.get(), nullptr);
        entries.emplace_back(entry);
        pump_job_progress(&job, false);
    }
    entries.shrink_to_fit();
}

RenderMovingObjectData::~RenderMovingObjectData() = default;

MovingMeshObjectBoxCache* RenderMovingObjectData::acquire_box_cache(MeshBase* mesh) {
    if (mesh == nullptr || mesh->part_count == 0) {
        return nullptr;
    }
    for (auto& entry : entries) {
        if (entry.mesh.get() != mesh || entry.box_cache.get() != nullptr) {
            continue;
        }
        auto* const created = new MovingMeshObjectBoxCache();
        entry.box_cache.reset(created);
        entry.box_cache->build(mesh);
        return entry.box_cache.get();
    }
    return nullptr;
}
}
