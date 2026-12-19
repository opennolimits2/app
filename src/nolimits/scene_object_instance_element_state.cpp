#include "nolimits/scene_object_instance_element_state.hpp"

#include "engine/node.hpp"
#include "engine/node_runtime_cache_node.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance_update.hpp"

namespace nolimits {
bool SceneObjectInstanceElementState::settle_element_changes(bool& changed) {
    auto const translation_was_changed = translation_changed;
    if (translation_was_changed) {
        translation_changed = false;
        changed = true;
    }
    if (rotation_changed) {
        rotation_changed = false;
        if (scale_changed) {
            scale_changed = false;
        }
        changed = true;
        return true;
    }
    if (scale_changed) {
        scale_changed = false;
        changed = true;
        return true;
    }
    return translation_was_changed;
}

void SceneObjectInstanceElementState::apply_pending_node_transform(engine::NodeRuntimeCacheNode* node) const {
    if (translation_changed) {
        node->translation_fixed = true;
        node->dirty = true;
        node->fixed_translation = translation;
    }
    if (rotation_changed) {
        node->dirty = true;
        node->rotation_fixed = true;
        rotation.rotation.to_matrix3x3(node->fixed_rotation);
    }
    if (scale_changed) {
        node->scale_fixed = true;
        node->dirty = true;
        node->fixed_scale = scale;
    }
}
}
