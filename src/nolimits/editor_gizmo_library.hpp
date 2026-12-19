#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/model.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/editor_gizmo_mesh.hpp"

#include <map>
#include <memory>
#include <string>

namespace nolimits {
struct EditorGizmoLibrary {
    std::map<std::string, engine::IntrusivePointer<EditObjectLevelOfDetailMesh>> meshes;
    engine::IntrusivePointer<engine::Model> owner;

    explicit EditorGizmoLibrary(engine::Model* model);
    EditorGizmoLibrary(EditorGizmoLibrary const&) = delete;
    EditorGizmoLibrary& operator=(EditorGizmoLibrary const&) = delete;
    EditorGizmoMesh find_mesh(char const* name);
    static EditorGizmoMesh find_shared_mesh(engine::JobState* job, char const* name);
};

inline std::unique_ptr<EditorGizmoLibrary> editor_gizmo_library;
}
