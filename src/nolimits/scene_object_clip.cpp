#include "nolimits/scene_object_clip.hpp"

#include "engine/face_list.hpp"
#include "engine/log_function.hpp"
#include "engine/model.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/nl2sco_editor_window.hpp"
#include "nolimits/scene_object.hpp"

#include <algorithm>
#include <string>

namespace nolimits {
void SceneObjectClip::assign(SceneObjectClip const& source) {
    mesh = source.mesh;
    distance = source.distance;
    fade_distance_factor = source.fade_distance_factor;
    whole_model = source.whole_model;
}

void SceneObjectClip::apply_to_mesh(engine::FilePath const* path, engine::MeshBase* target_mesh, bool apply_fade) const {
    auto* const head = target_mesh->node_container();
    auto* last = head;
    float previous_distance = 0.0f;
    while (last->next != nullptr) {
        previous_distance = last->distance;
        last = last->next.get();
    }
    if (previous_distance >= distance) {
        auto const names = model_object_names(path);
        std::string text;
        path->get_text(text);
        engine::log_warning("%s: ignoring clip for %s with name '%s' because distance of last LOD is >= than clip distance\n", text.c_str(),
                          names.singular, target_mesh->name.c_str());
        return;
    }
    last->distance = distance;
    if (apply_fade) {
        last->set_fade(true, fade_distance_factor);
    }
}
}
