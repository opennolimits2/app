#include "engine/occlusion_culling.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/material.hpp"
#include "engine/model.hpp"
#include "engine/renderer.hpp"

#include <array>
#include <cstdint>

namespace engine {
void OccluderMeshList::set_view_mask(std::int32_t const& value) {
    if (view_mask == value) {
        return;
    }
    view_mask = value;
    for (auto& mesh : meshes) {
        mesh.view_mask = static_cast<std::uint32_t>(value);
    }
}

void OccluderMeshList::build_from_model(Model const* model) {
    meshes.clear();
    auto has_enabled_material = false;
    for (auto const& material : model->materials) {
        if (static_cast<Material const*>(material.get())->is_occluder()) {
            has_enabled_material = true;
            break;
        }
    }
    if (has_enabled_material) {
        for (auto const& node : model->nodes) {
            auto* const owner = node->owner.get();
            if (owner == nullptr) {
                continue;
            }
            auto* const mesh = owner->mesh.get();
            if (mesh == nullptr) {
                continue;
            }
            auto& created = meshes.emplace_front();
            if (!created.build(mesh, nullptr, node.get())) {
                meshes.pop_front();
            }
        }
    }
    auto const mask = view_mask;
    for (auto& mesh : meshes) {
        mesh.view_mask = static_cast<std::uint32_t>(mask);
    }
}
}
