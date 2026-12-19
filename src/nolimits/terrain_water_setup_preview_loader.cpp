#include "nolimits/terrain_water_setup_preview_loader.hpp"

#include "engine/string_tools.hpp"
#include "nolimits/terrain_layers_setup.hpp"
#include "nolimits/terrain_water_setup.hpp"

#include <string>

namespace nolimits {
bool TerrainWaterSetupPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path,
                                                        engine::gui::PreviewInformation& information) {
    engine::FilePath unused_first_path;
    engine::FilePath unused_second_path;
    std::string extension;
    std::string description;
    if (path.text.empty()) {
        return true;
    }
    path.get_extension(extension);
    if (engine::compare_case_insensitive_utf8(extension.c_str(), ".nl2TerrainWater") != 0) {
        return true;
    }
    TerrainWaterSetupScope scope;
    if (!scope.setup.load(job, path)) {
        return true;
    }
    description = scope.setup.description;
    if (scope.setup.preview != nullptr) {
        information.set_summary(description);
        information.set_bitmap(scope.setup.preview.get(), false);
    }
    return true;
}
}
