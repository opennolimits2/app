#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"

namespace nolimits {
struct MultiBrowserDialog;

struct MaterialPreviewLoader : engine::gui::BitmapPreviewLoader {
    using BitmapPreviewLoader::BitmapPreviewLoader;

    bool read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) override;
};

MultiBrowserDialog* open_material_browser(bool with_library_category, char const* category, engine::FilePath const& base, bool select_base);
}
