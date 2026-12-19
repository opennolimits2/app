#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/job_state.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"

namespace nolimits {
struct TerrainLayerSetupPreviewLoader : engine::gui::BitmapPreviewLoader {
    using BitmapPreviewLoader::BitmapPreviewLoader;

    bool read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) override;
};
}
