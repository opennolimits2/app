#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/gui/preview_loader.hpp"

#include <cstdint>

namespace engine {
struct JobState;
}

namespace engine::gui {
struct BitmapPreviewLoader : PreviewLoader {
    bool keeps_alpha = true;
    bool reads_text_only = false;
    bool shows_dimensions = false;

    explicit BitmapPreviewLoader(bool shows_dimensions);
    bool read_information(JobState& job, FilePath const& path, PreviewInformation& information) override;

    static FilePath no_preview_image_path();
};
}
