#include "nolimits/support_prefab_preview_loader.hpp"

#include "engine/file_path.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/support_prefab.hpp"

#include <string>

namespace nolimits {
bool SupportPrefabPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    SupportPrefab prefab;
    if (!prefab.load(job, path)) {
        return BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
    }
    if (!prefab.preview.text.empty() && BitmapPreviewLoader::read_information(job, prefab.preview, information)) {
        information.set_summary(prefab.description);
        return true;
    }
    if (!BitmapPreviewLoader::read_information(job, no_preview_image_path(), information)) {
        return false;
    }
    information.set_summary(prefab.description);
    return true;
}
}
