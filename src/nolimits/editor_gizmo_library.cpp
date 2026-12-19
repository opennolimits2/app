#include "nolimits/editor_gizmo_library.hpp"

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/scene_model.hpp"
#include "engine/standard_mesh.hpp"
#include "nolimits/edit_object_level_of_detail_mesh.hpp"
#include "nolimits/editor_gizmo_mesh.hpp"
#include "nolimits/pick_object.hpp"

#include <cfloat>
#include <cstdint>
#include <memory>
#include <string>

namespace nolimits {

EditorGizmoLibrary::EditorGizmoLibrary(engine::Model* model) : owner(engine::IntrusivePointer<engine::Model>::retained(model)) {}

EditorGizmoMesh EditorGizmoLibrary::find_mesh(char const* name) {
    EditorGizmoMesh result;
    if (owner == nullptr) {
        return result;
    }
    std::string const key(name);
    if (auto const found = meshes.find(key); found != meshes.end()) {
        result.mesh = found->second;
        return result;
    }
    auto* const model = owner.get();
    auto const mesh_total = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t index = 0; index < mesh_total; ++index) {
        auto const mesh = model->mesh_reference(index);
        auto* const standard = mesh->as_standard_mesh();
        if (standard == nullptr || mesh->name != name) {
            continue;
        }
        auto* const level_of_detail_mesh = new EditObjectLevelOfDetailMesh;
        result.mesh.reset(level_of_detail_mesh);
        level_of_detail_mesh->add_level(0, FLT_MAX, standard, true);
        break;
    }
    meshes.try_emplace(key, result.mesh);
    return result;
}

EditorGizmoMesh EditorGizmoLibrary::find_shared_mesh(engine::JobState* job, char const* name) {
    auto& library = editor_gizmo_library;
    if (library == nullptr) {
        engine::FilePath const file("base:data/objects/move_cross.lwo");
        engine::FilePath directory(file);
        directory.reduce_to_directory();
        engine::SceneLoadOptions options;
        auto model = engine::load_scene_model(*job, file, directory, &options);
        library = std::make_unique<EditorGizmoLibrary>(model.get());
    }
    return library->find_mesh(name);
}
}
