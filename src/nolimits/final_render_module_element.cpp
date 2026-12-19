#include "nolimits/final_render_module_element.hpp"

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/render_object.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/track_lod_mesh.hpp"

namespace nolimits {
void FinalRenderModuleElement::attach_lod_mesh(engine::JobState* job_state, TrackLodMesh const* lod_mesh, PathTable* table,
                                                 bool apply_instancing_flags) {
    if (lod_mesh->mesh == nullptr) {
        return;
    }
    engine::IntrusivePointer<engine::Model> model{new engine::Model()};
    model->add_mesh(lod_mesh->mesh.get());
    for (auto const& reference : lod_mesh->references) {
        model->add_material(reference.get(), true);
    }
    engine::ShaderFlag flags{};
    attach_model(job_state, table, model.get(), &flags, lod_mesh->level, apply_instancing_flags);
    model.reset();
    if (lod_mesh->mesh == nullptr || !lod_mesh->has_secondary_mesh) {
        return;
    }
    auto const secondary_mesh = lod_mesh->mesh->create_secondary_mesh(false);
    set_mesh_reference(secondary_mesh.get());
}
}
