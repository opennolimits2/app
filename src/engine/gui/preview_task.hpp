#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_preview_image_manager.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/mutex.hpp"
#include "engine/ref_object.hpp"

#include <cstdint>
#include <string>

namespace engine::gui {
struct PreviewTask {
    std::string text;
    FilePath path;
    std::int32_t width = 0;
    std::int32_t height = 0;
    PreviewTaskState state = PreviewTaskState::empty;
    IntrusivePointer<engine::Bitmap> bitmap;
    IntrusivePointer<RefObject> loader;

    bool is_same_request(PreviewTask const& wanted) const;
    void reset();
    void load_preview();

private:
    static std::int32_t round_half_away(float value);
};
}
