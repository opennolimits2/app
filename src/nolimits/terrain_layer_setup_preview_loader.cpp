#include "nolimits/terrain_layer_setup_preview_loader.hpp"

#include "engine/string_tools.hpp"
#include "nolimits/terrain_layers_setup.hpp"
#include "nolimits/terrain_water_setup.hpp"

#include <string>

namespace nolimits {
bool TerrainLayerSetupPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path,
                                                        engine::gui::PreviewInformation& information) {
    engine::FilePath unused_first_path;
    engine::FilePath unused_second_path;
    std::string extension;
    std::string summary;
    if (path.text.empty()) {
        return false;
    }
    path.get_extension(extension);
    if (engine::compare_case_insensitive_utf8(extension.c_str(), ".nl2TerrainLayers") == 0) {
        TerrainLayersSetupScope scope;
        if (scope.setup.load(job, path)) {
            if (!scope.setup.description.empty()) {
                summary = scope.setup.description;
            } else {
                summary = std::to_string(scope.setup.layer_count);
                summary.append(" layer");
                if (scope.setup.layer_count >= 2) {
                    summary.push_back('s');
                }
            }
            if (scope.setup.preview != nullptr) {
                information.set_summary(summary);
                information.set_bitmap(scope.setup.preview.get(), false);
                return true;
            }
        }
    }
    auto const read = BitmapPreviewLoader::read_information(job, no_preview_image_path(), information);
    information.set_summary(summary);
    return read;
}
}
