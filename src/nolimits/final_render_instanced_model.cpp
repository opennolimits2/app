#include "nolimits/final_render_instanced_model.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "nolimits/track.hpp"

#include <cstdint>

namespace nolimits {
void FinalRenderInstancedModel::build(engine::JobState* context, FinalRenderObjectCreateElementInterface* elements) {
    engine::IntrusivePointer<engine::RefObject> owner;
    engine::Model* merged = nullptr;
    auto const count = static_cast<std::uint64_t>(elements->element_count());
    if (count == 0) {
        return;
    }
    for (std::uint64_t index = 0; index != count; ++index) {
        auto* const element = elements->element(index);
        if (element == nullptr) {
            continue;
        }
        auto* const element_mesh = element->mesh_reference.get();
        if (element_mesh == nullptr) {
            continue;
        }
        if (merged == nullptr) {
            merged = new engine::Model();
            owner.reset(merged);
        }
        merged->add_mesh(element_mesh);
        element->clear_mesh_reference();
    }
    if (merged == nullptr) {
        return;
    }
    merged->update_material_list();
    merged->merge_meshes();
    if (merged->has_meshes()) {
        auto const merged_mesh = merged->mesh_reference(0);
        {
            engine::FilePath path;
            merged_mesh->bounds(*context, path);
        }
        merged_mesh->compute_bounding_box(&bounding_box, nullptr);
        mesh = merged_mesh;
    }
}
}
