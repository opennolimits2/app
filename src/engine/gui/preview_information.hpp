#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct PreviewInformation {
    IntrusivePointer<engine::Bitmap> bitmap;
    std::string summary;
    std::string details;
    bool used_fallback = true;

    void set_bitmap(engine::Bitmap* replacement, bool is_fallback);
    void set_summary(std::string const& text);
    void set_details(std::string const& text);
};
}
