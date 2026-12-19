#include "nolimits/editor_tool_icon.hpp"

#include "engine/bitmap.hpp"
#include "engine/bitmap_size.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/renderer.hpp"
#include "engine/scalar_math.hpp"
#include "nolimits/bitmap_cache.hpp"
#include "nolimits/edit_view_input.hpp"
#include "nolimits/editor.hpp"

namespace nolimits {
engine::IntrusivePointer<engine::gui::SystemCursor> EditorToolIcon::cursor(BitmapCache* bitmap_cache) {
    if (image == nullptr) {
        engine::JobState job;
        auto bitmap = bitmap_cache->cached_bitmap(&job, &path, true);
        if (bitmap.get() != nullptr) {
            auto* const icon_bitmap = static_cast<engine::Bitmap*>(bitmap.get());
            auto const hot_spot_x = engine::round_to_integer(atlas_position.x * static_cast<float>(icon_bitmap->size.width));
            auto const hot_spot_y = engine::round_to_integer(atlas_position.y * static_cast<float>(icon_bitmap->size.height));
            auto created = engine::Renderer::instance()->create_image_cursor(icon_bitmap, hot_spot_x, hot_spot_y);
            image.reset(static_cast<engine::RefObject*>(created.release_ownership()));
        }
    }
    return engine::IntrusivePointer<engine::gui::SystemCursor>::retained(static_cast<engine::gui::SystemCursor*>(image.get()));
}

EditorToolIcon& EditorToolIcon::operator=(EditorToolIcon const& other) {
    image = other.image;
    path.assign(other.path);
    atlas_position = other.atlas_position;
    return *this;
}

void EditorToolIcon::set_file(char const* directory, char const* file, engine::Vector2<float> const* position) {
    path.assign_text(directory);
    path.append_component(file);
    atlas_position = *position;
}
}
