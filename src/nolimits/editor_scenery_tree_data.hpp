#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <memory>

namespace nolimits {

struct NLSceneObject;
struct SceneObjectInstance;

struct EditorSceneryTreeData : engine::RefObject {
    ~EditorSceneryTreeData() override;

    std::shared_ptr<NLSceneObject> scene_object;
    engine::IntrusivePointer<SceneObjectInstance> instance;
};

}
