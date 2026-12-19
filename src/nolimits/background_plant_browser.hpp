#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"

namespace nolimits {
struct MultiBrowserDialog;

struct BackgroundPlantPreviewLoader : engine::gui::BitmapPreviewLoader {
    using BitmapPreviewLoader::BitmapPreviewLoader;

    bool read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) override;
};


MultiBrowserDialog* open_background_plant_browser(char const* category, engine::FilePath const& base, bool select_base);
}
