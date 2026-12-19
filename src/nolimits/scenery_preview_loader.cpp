#include "nolimits/scenery_preview_loader.hpp"

#include "engine/file_path.hpp"
#include "engine/job_used_in_scope.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <string>

namespace nolimits {
bool SceneryPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    engine::FilePath unused_path;
    std::string extension;
    SceneObjectData scene_object;
    bool succeeded = false;
    bool failed = false;
    if (!path.text.empty()) {
        path.get_extension(extension);
        engine::to_lower(extension);
        if (extension == ".nl2sco" && scene_object.load(job, path, developer_mode())) {
            if (!scene_object.preview_path.text.empty()) {
                bool loaded = false;
                {
                    engine::JobUsedInScope const used_in(job, path);
                    loaded = BitmapPreviewLoader::read_information(job, scene_object.preview_path, information);
                }
                succeeded = loaded;
                failed = !loaded;
            }
            information.set_summary(scene_object.description);
        }
    }
    if (succeeded || failed) {
        return succeeded;
    }
    if (!BitmapPreviewLoader::read_information(job, no_preview_image_path(), information)) {
        return false;
    }
    if (!scene_object.description.empty()) {
        information.set_summary(scene_object.description);
    }
    return true;
}
}
