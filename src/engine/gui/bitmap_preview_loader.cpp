#include "engine/gui/bitmap_preview_loader.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/job_state.hpp"
#include "engine/text_format.hpp"

namespace engine::gui {
BitmapPreviewLoader::BitmapPreviewLoader(bool shows_dimensions) : shows_dimensions(shows_dimensions) {}

FilePath BitmapPreviewLoader::no_preview_image_path() {
    return FilePath("base:data/icons/document_nopreview.png");
}

bool BitmapPreviewLoader::read_information(JobState& job, FilePath const& path, PreviewInformation& information) {
    information.bitmap.reset();
    information.summary.clear();
    information.details.clear();
    information.used_fallback = true;
    auto bitmap = load_bitmap(job, path);
    auto const loaded_requested = bitmap.get() != nullptr;
    if (loaded_requested) {
        if (!keeps_alpha) {
            bitmap->set_alpha(0xff);
        }
        if (shows_dimensions) {
            format_text(information.summary, "%dx%d", bitmap->size.width, bitmap->size.height);
        }
    } else {
        bitmap = load_bitmap(job, no_preview_image_path());
    }
    if (bitmap.get() == nullptr) {
        return false;
    }
    information.bitmap = IntrusivePointer<engine::Bitmap>::retained(bitmap.get());
    information.used_fallback = !loaded_requested;
    return true;
}
}
