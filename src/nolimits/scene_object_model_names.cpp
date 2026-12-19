#include "engine/log_function.hpp"
#include "engine/model.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/model_object_names.hpp"
#include "nolimits/scene_object.hpp"

#include <cstdint>
#include <string>

namespace nolimits {

bool check_unique_lod_names(engine::FilePath const* path, engine::Model* model, bool base_lod, bool base_single_mesh, bool* single_mesh) {
    auto const names = model_object_names(path);
    auto const count = static_cast<std::int32_t>(model->mesh_count());
    *single_mesh = count == 1;
    if (base_lod || base_single_mesh) {
        if (count == 1) {
            return true;
        }
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const mesh = model->mesh_reference(index);
        auto const* name = mesh->name.c_str();
        if (engine::is_blank(name)) {
            std::string text;
            path->get_text(text);
            engine::log_warning("%s: Unnamed %s detected. All %s in a 3D file require unique (non-empty) names when LODs are specified, LODs will be disabled\n",
                              text.c_str(), names.singular, names.plural);
            return false;
        }
        for (auto other_index = index + 1; other_index < count; ++other_index) {
            auto const other = model->mesh_reference(other_index);
            if (engine::is_blank(other->name.c_str())) {
                continue;
            }
            if (other->name == name) {
                std::string text;
                path->get_text(text);
                engine::log_warning(
                    "%s: Two or more %s with the same name '%s' detected. All %s in a 3D file require unique (non-empty) names when LODs are specified, LODs will be disabled\n",
                    text.c_str(), names.plural, name, names.plural);
                return false;
            }
        }
    }
    return true;
}

}
