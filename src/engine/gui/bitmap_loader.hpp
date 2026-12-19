#pragma once

#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

namespace engine {
struct Bitmap;
struct FilePath;
struct JobState;
}

namespace engine::gui {

struct Size;

struct BitmapLoader : RefObject {
    virtual IntrusivePointer<RefObject> cached_bitmap(engine::JobState* job, engine::FilePath const* path, bool fix_alpha) = 0;
    virtual IntrusivePointer<RefObject> cached_scaled_bitmap(engine::Bitmap* source, Size const* size) = 0;
};

}
