#include "engine/face_list.hpp"
#include "engine/log_function.hpp"
#include "engine/model.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/scene_object.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

namespace {

void report_clip_not_found(engine::FilePath const* path, SceneObjectClip const& clip) {
    auto const names = model_object_names(path);
    std::string text;
    path->get_text(text);
    engine::log_warning("%s: %s with name '%s' from clip not found. Clip will be ignored\n", text.c_str(), names.singular, clip.mesh.c_str());
}

}

void apply_lod_clips(engine::FilePath const* path, engine::Model* model, std::vector<SceneObjectClip>* clips, bool apply_fade) {
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    if (clips->empty()) {
        return;
    }
    if (mesh_count <= 0) {
        for (auto const& clip : *clips) {
            if (clip.whole_model != 0) {
                continue;
            }
            if (clip.mesh.empty()) {
                continue;
            }
            report_clip_not_found(path, clip);
        }
        return;
    }
    for (auto const& clip : *clips) {
        auto applied = false;
        for (std::int32_t mesh_index = 0; mesh_index < mesh_count; ++mesh_index) {
            auto const mesh = model->mesh_reference(mesh_index);
            if (clip.whole_model != 0) {
                auto const named_by_other_clip =
                    std::ranges::any_of(*clips, [&mesh](SceneObjectClip const& other) { return other.whole_model == 0 && other.mesh == mesh->name; });
                if (named_by_other_clip) {
                    continue;
                }
            } else if (clip.mesh != mesh->name.c_str()) {
                continue;
            }
            clip.apply_to_mesh(path, mesh.get(), apply_fade);
            applied = true;
        }
        if (applied) {
            continue;
        }
        if (clip.whole_model != 0) {
            continue;
        }
        if (clip.mesh.empty()) {
            continue;
        }
        report_clip_not_found(path, clip);
    }
}

}
