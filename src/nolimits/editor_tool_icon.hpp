#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/system_cursor.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/vector.hpp"

namespace nolimits {
struct BitmapCache;

struct EditorToolIcon {
    engine::IntrusivePointer<engine::RefObject> image;
    engine::FilePath path;
    engine::Vector2<float> atlas_position;

    EditorToolIcon() = default;
    EditorToolIcon(EditorToolIcon const& other) = default;
    EditorToolIcon& operator=(EditorToolIcon const& other);

    void set_file(char const* directory, char const* file, engine::Vector2<float> const* position);
    engine::IntrusivePointer<engine::gui::SystemCursor> cursor(BitmapCache* bitmap_cache);
};
}
