#include "engine/gui/preview_information.hpp"

#include "engine/job_state.hpp"

#include <string>

namespace engine::gui {
void PreviewInformation::set_bitmap(engine::Bitmap* replacement, bool is_fallback) {
    if (bitmap.get() != replacement) {
        bitmap = engine::IntrusivePointer<engine::Bitmap>::retained(replacement);
    }
    used_fallback = is_fallback;
}

void PreviewInformation::set_summary(std::string const& text) {
    summary = text;
}

void PreviewInformation::set_details(std::string const& text) {
    details = text;
}
}
