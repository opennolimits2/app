#include "nolimits/script_preview_loader.hpp"

#include "engine/file_path.hpp"
#include "nolimits/scene_object_data.hpp"
#include "nolimits/script.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/support_template_or_prefab.hpp"

#include <string>

namespace nolimits {
bool ScriptPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    Script script;
    std::string description;
    if (script.load_file(&job, &path)) {
        description = script.description;
        if (!script.preview_path.text.empty() && BitmapPreviewLoader::read_information(job, script.preview_path, information)) {
            if (!description.empty()) {
                information.set_summary(description);
            }
            return true;
        }
    }
    if (!BitmapPreviewLoader::read_information(job, no_preview_image_path(), information)) {
        return false;
    }
    if (!description.empty()) {
        information.set_summary(description);
    }
    return true;
}
}
